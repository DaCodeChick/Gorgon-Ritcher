#include "provenance.hpp"
#include "test_check_support.hpp"
#include "test_file_support.hpp"
#include "test_m10_support.hpp"

#include <ct/content/battle_definition.hpp>
#include <ct/content/definition.hpp>
#include <ct/content/field_definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/presentation_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/content_io/authored_content.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <print>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace
{

using CT::Conversion::ConversionLimits;
using CT::Conversion::ConversionOutcome;
using CT::Conversion::ConversionReport;
using CT::Conversion::CoverageRow;
using CT::Conversion::DiagnosticCategory;
using CT::Conversion::DiagnosticEntry;
using CT::Conversion::IsSafeOutputRelativePath;
using CT::Conversion::ProvenanceEntry;
using CT::Conversion::RevisionIdentification;
using CT::Conversion::RevisionStatus;
using CT::Conversion::ROMReader;
using CT::Conversion::ROMRevisionSpec;
using CT::Conversion::SemanticModel;
using CT::Core::ErrorCategory;
using CT::Core::Status;

namespace Check = TestCheck;

constexpr std::string_view SyntheticCampaign = "ct.us.core:campaign.definition/us_reference";
constexpr std::string_view HeadlessPath = CT_M10_HEADLESS;
constexpr std::string_view ConverterToolPath = CT_M10_CONVERTER_TOOL;
constexpr std::string_view PersistenceToolPath = CT_M10_PERSISTENCE_TOOL;

std::map<std::string, std::string>& References()
{
  static std::map<std::string, std::string> references;
  return references;
}

void RecordReference(const std::string& label, std::string_view text)
{
  const std::string digest = CT::Conversion::CalculateSHA256(
    std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
  References()[label] = digest;
  if (std::getenv("CT_M10_PRINT_REFERENCES") != nullptr)
    std::println("m10-reference {} {}", label, digest);
}

std::string ShellQuote(std::string_view value)
{
  std::string out = "'";
  for (const char character : value)
    if (character == '\'')
      out += "'\\''";
    else
      out.push_back(character);
  out.push_back('\'');
  return out;
}

class ProcessPipe
{
public:
  explicit ProcessPipe(std::FILE* file) : file_(file) {}

  ~ProcessPipe()
  {
    if (file_ != nullptr)
      pclose(file_);
  }

  ProcessPipe(const ProcessPipe&) = delete;
  ProcessPipe& operator=(const ProcessPipe&) = delete;

  std::FILE* Get() const { return file_; }

  int Close()
  {
    std::FILE* const file = file_;
    file_ = nullptr;
    return pclose(file);
  }

private:
  std::FILE* file_ = nullptr;
};

int RunCommand(const std::string& command, std::string& output)
{
  output.clear();
  ProcessPipe pipe(popen(command.c_str(), "r"));
  if (pipe.Get() == nullptr)
    return -1;
  char buffer[4096];
  while (std::fgets(buffer, sizeof(buffer), pipe.Get()) != nullptr)
    output += buffer;
  const int status = pipe.Close();
  if (status == -1)
    return -1;
  if ((status & 0x7F) == 0)
    return (status >> 8) & 0xFF;
  return -1;
}

const CoverageRow* FindRow(const ConversionReport& report, std::string_view family)
{
  for (const CoverageRow& row : report.coverage)
    if (row.family == family)
      return &row;
  return nullptr;
}

bool HasDiagnostic(const ConversionReport& report, std::string_view family, DiagnosticCategory category,
                   std::string_view limitation)
{
  for (const DiagnosticEntry& entry : report.diagnostics)
    if ((family.empty() || entry.family == family) && entry.category == category &&
        (limitation.empty() || entry.limitation == limitation))
      return true;
  return false;
}

const DiagnosticEntry* FindDiagnostic(const ConversionReport& report, std::string_view family,
                                      DiagnosticCategory category, std::string_view limitation)
{
  for (const DiagnosticEntry& entry : report.diagnostics)
    if ((family.empty() || entry.family == family) && entry.category == category &&
        (limitation.empty() || entry.limitation == limitation))
      return &entry;
  return nullptr;
}

std::vector<std::uint8_t> BuildLayout(std::uint8_t sizes, std::uint8_t switches,
                                      const std::vector<std::uint8_t>& ground)
{
  const std::uint32_t width = ((static_cast<std::uint32_t>(sizes) & 3u) + 1u) * 16u;
  const std::uint32_t height = (((static_cast<std::uint32_t>(sizes) >> 2u) & 3u) + 1u) * 16u;
  const std::uint32_t width2 = (((static_cast<std::uint32_t>(sizes) >> 4u) & 3u) + 1u) * 16u;
  const std::uint32_t height2 = (((static_cast<std::uint32_t>(sizes) >> 6u) & 3u) + 1u) * 16u;
  const bool hasThird = (switches & 0x80u) != 0u;
  const std::uint32_t width3 = ((static_cast<std::uint32_t>(switches) & 3u) + 1u) * 16u;
  const std::uint32_t height3 = (((static_cast<std::uint32_t>(switches) >> 2u) & 3u) + 1u) * 16u;
  std::vector<std::uint8_t> data(6u, 0u);
  data[0] = sizes;
  data[1] = switches;
  data.resize(6u + static_cast<std::size_t>(width * height) + static_cast<std::size_t>(width2 * height2) +
              (hasThird ? static_cast<std::size_t>(width3 * height3) : 0u));
  data.insert(data.end(), ground.begin(), ground.end());
  return data;
}

void AppendLiteral(std::vector<std::uint8_t>& ground, std::uint8_t first, std::uint8_t second, std::uint8_t third)
{
  ground.push_back(static_cast<std::uint8_t>(first & 0x7Fu));
  ground.push_back(second);
  ground.push_back(third);
}

void AppendRun(std::vector<std::uint8_t>& ground, std::uint8_t first, std::uint8_t second, std::uint8_t third,
               std::uint8_t count)
{
  ground.push_back(static_cast<std::uint8_t>(first | 0x80u));
  ground.push_back(second);
  ground.push_back(third);
  ground.push_back(count);
}

Status ExtractLayout(const std::vector<std::uint8_t>& layout, ConversionLimits limits, SemanticModel& model,
                     ConversionReport& report)
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImageWithLayout(layout);
  ROMReader reader;
  if (Status status = ROMReader::Create(image.bytes, limits, reader); !status)
    return status;
  return CT::Conversion::ExtractSemantics(reader, limits, model, report);
}

void Expect(bool condition, std::string_view message);

void ExpectNoTemporaryArtifacts(const std::filesystem::path& directory)
{
  for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory))
  {
    const std::string name = entry.path().filename().string();
    if (name.rfind(".ctconvert-stage-", 0u) == 0u || name.rfind(".ctconvert-backup-", 0u) == 0u)
      Expect(false, "temporary staging or backup artifact remains");
  }
}

std::string DestinationTokenFor(std::string_view name)
{
  const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(name.data()), name.size());
  return CT::Conversion::CalculateSHA256(bytes).substr(0u, 16u);
}

std::string ReadBinaryFile(const std::filesystem::path& path)
{
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return {};
  return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

std::map<std::string, std::string> ReadTree(const std::filesystem::path& root)
{
  std::map<std::string, std::string> files;
  for (const std::filesystem::recursive_directory_iterator::value_type& entry :
       std::filesystem::recursive_directory_iterator(root))
    if (entry.is_regular_file())
      files[std::filesystem::relative(entry.path(), root).generic_string()] = ReadBinaryFile(entry.path());
  return files;
}

const CT::Content::ResolvedDefinition* FindDefinition(const CT::Content::ResolvedContent& resolved,
                                                      std::string_view identity)
{
  for (const CT::Content::ResolvedDefinition& definition : resolved.Definitions())
    if (CT::Content::DefinitionID(definition.definition).Canonical() == identity)
      return &definition;
  return nullptr;
}

int failures = 0;

void Expect(bool condition, std::string_view message)
{
  if (!condition)
  {
    ++failures;
    std::println(stderr, "FAIL {}", message);
  }
}

int TestIdentification()
{
  const std::string abc = "abc";
  Expect(CT::Conversion::CalculateSHA256(
           std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(abc.data()), abc.size())) ==
           "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
         "SHA-256 known vector");
  Expect(CT::Conversion::CalculateLegacyDigest(
           std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(abc.data()), abc.size())) ==
           "a9993e364706816aba3e25717850c26c9cd0d89d",
         "legacy digest known vector");
  const std::string digits = "123456789";
  Expect(CT::Conversion::CalculateCRC32(std::span<const std::uint8_t>(
           reinterpret_cast<const std::uint8_t*>(digits.data()), digits.size())) == 0xCBF43926u,
         "CRC-32 known vector");

  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);

  const RevisionIdentification defaultIdentification = CT::Conversion::IdentifyROMBytes(image.bytes);
  Expect(defaultIdentification.status == RevisionStatus::UnknownRevision, "default catalog refuses synthetic digest");
  Expect(!defaultIdentification.supported, "default identification unsupported flag");
  Expect(defaultIdentification.size == image.bytes.size(), "identification size");
  Expect(defaultIdentification.sha256 == image.digest, "identification digest");

  const RevisionIdentification syntheticIdentification = CT::Conversion::IdentifyROMBytes(image.bytes, catalog);
  Expect(syntheticIdentification.status == RevisionStatus::Supported, "explicit catalog identifies synthetic revision");
  Expect(syntheticIdentification.supported, "synthetic identification supported flag");
  Expect(syntheticIdentification.mapMode == 0x31u && syntheticIdentification.chipType == 0x02u &&
           syntheticIdentification.developer == 0x33u && syntheticIdentification.revision == 0x00u,
         "synthetic identification header fields");
  RecordReference("identification-supported", std::string(CT::Conversion::ToString(syntheticIdentification.status)) +
                                                "|" + syntheticIdentification.sha256);

  std::vector<std::uint8_t> truncated(image.bytes.begin(), image.bytes.end() - 1u);
  Expect(CT::Conversion::IdentifyROMBytes(truncated).status == RevisionStatus::TruncatedImage, "truncated image");
  std::vector<std::uint8_t> oversized = image.bytes;
  oversized.push_back(0u);
  Expect(CT::Conversion::IdentifyROMBytes(oversized).status == RevisionStatus::InvalidImage, "oversized image");
  std::vector<std::uint8_t> copier(CT::Conversion::AuthorizedRevisionBytes + 512u, 0u);
  Expect(CT::Conversion::IdentifyROMBytes(copier).status == RevisionStatus::UnexpectedCopierHeader,
         "copier header refused");
  std::vector<std::uint8_t> badMapping = image.bytes;
  badMapping[0xFFC0u + 0x15u] = 0x20u;
  Expect(CT::Conversion::IdentifyROMBytes(badMapping).status == RevisionStatus::UnsupportedMapping,
         "unsupported mapping");
  std::vector<std::uint8_t> badComplement = image.bytes;
  CT::ConversionTest::WriteU16(badComplement, 0xFFC0u + 0x1Cu, 0x1111u);
  Expect(CT::Conversion::IdentifyROMBytes(badComplement).status == RevisionStatus::HeaderInconsistency,
         "header complement inconsistency");
  std::vector<std::uint8_t> otherRevision = image.bytes;
  otherRevision[0xFFC0u + 0x1Bu] = 0x01u;
  Expect(CT::Conversion::IdentifyROMBytes(otherRevision).status == RevisionStatus::UnsupportedRevision,
         "recognized unsupported revision");
  std::vector<std::uint8_t> unknownHeader = image.bytes;
  unknownHeader[0xFFC0u + 0x1Au] = 0x22u;
  Expect(CT::Conversion::IdentifyROMBytes(unknownHeader).status == RevisionStatus::UnknownRevision,
         "unknown revision family");
  ROMRevisionSpec wrongSpec = spec;
  wrongSpec.checksum = 0x0102u;
  wrongSpec.complement = 0xFEFDu;
  Expect(CT::Conversion::IdentifyROMBytes(image.bytes, std::span<const ROMRevisionSpec>(&wrongSpec, 1u)).status ==
           RevisionStatus::HeaderInconsistency,
         "catalog field mismatch");
  RecordReference("identification-unsupported",
                  std::string(CT::Conversion::ToString(RevisionStatus::UnsupportedRevision)) + "|" +
                    std::to_string(otherRevision.size()));

  RevisionIdentification pathIdentification;
  const Status missingStatus =
    CT::Conversion::IdentifyROMPath(std::filesystem::path("/nonexistent/ct-m10-missing-image.bin"), pathIdentification);
  Expect(!missingStatus && pathIdentification.status == RevisionStatus::IOError, "missing input path");
  Check::CheckError(missingStatus, ErrorCategory::Validation, "conversion.input_io", "missing identification status",
                    __FILE__, __LINE__);
  return failures;
}

int TestDefensiveReadingAndDecompression()
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  ConversionLimits limits;
  ROMReader reader;
  Check::CheckOk(ROMReader::Create(image.bytes, limits, reader), "reader create", __FILE__, __LINE__);
  std::uint32_t value32 = 0;
  Check::CheckOk(reader.ReadU32LE(0x200000u, value32), "reader U32", __FILE__, __LINE__);
  Expect(value32 == 0u, "zero image slice");
  std::uint64_t offset = 0;
  Check::CheckOk(reader.TranslateAddress(0xC00000u, offset), "translate base", __FILE__, __LINE__);
  Expect(offset == 0u, "base translation");
  Check::CheckError(reader.TranslateAddress(0xBFFFFFu, offset), ErrorCategory::Validation, "conversion.invalid_address",
                    "below canonical range", __FILE__, __LINE__);
  Check::CheckError(reader.TranslateAddress(0x1000000u, offset), ErrorCategory::Validation,
                    "conversion.invalid_address", "above canonical range", __FILE__, __LINE__);
  std::span<const std::uint8_t> span;
  Check::CheckError(reader.ReadSpan(CT::Conversion::AuthorizedRevisionBytes - 1u, 2u, span),
                    ErrorCategory::MalformedInput, "conversion.read_out_of_range", "truncated read", __FILE__,
                    __LINE__);
  std::uint8_t byte = 0;
  Check::CheckError(reader.ReadU8(CT::Conversion::AuthorizedRevisionBytes, byte), ErrorCategory::MalformedInput,
                    "conversion.read_out_of_range", "offset at end", __FILE__, __LINE__);
  std::uint16_t value16 = 0;
  Check::CheckError(reader.ReadAddressU16LE(0xFFFFFFu, value16), ErrorCategory::MalformedInput,
                    "conversion.read_out_of_range", "address end read", __FILE__, __LINE__);
  std::vector<std::uint16_t> table;
  Check::CheckError(reader.ReadU16Table(0xC00000u, 4u, 2u, table), ErrorCategory::ResourceExhausted,
                    "conversion.limit_exceeded", "table count limit", __FILE__, __LINE__);
  std::uint32_t pointer = 0;
  Check::CheckError(reader.ReadPointerTableEntry(0xC00000u, 2u, 2u, pointer), ErrorCategory::MalformedInput,
                    "conversion.pointer_index", "pointer index bound", __FILE__, __LINE__);
  ConversionLimits smallInput = limits;
  smallInput.maxInputBytes = 1024u;
  ROMReader tooLarge;
  Check::CheckError(ROMReader::Create(image.bytes, smallInput, tooLarge), ErrorCategory::ResourceExhausted,
                    "conversion.input_limit", "input size limit", __FILE__, __LINE__);

  // Literal-only compressed stream.
  std::vector<std::uint8_t> stream(1u * 1024u * 1024u, 0u);
  const std::string payload = "ABCDEFGH";
  std::vector<std::uint8_t> payloadBytes(payload.begin(), payload.end());
  CT::ConversionTest::WriteLiteralStream(stream, 0u, payloadBytes);
  ROMReader streamReader;
  Check::CheckOk(ROMReader::Create(stream, limits, streamReader), "stream reader", __FILE__, __LINE__);
  std::vector<std::uint8_t> decoded;
  std::size_t consumed = 0;
  Check::CheckOk(CT::Conversion::DecompressAt(streamReader, 0xC00000u, limits, decoded, consumed),
                 "literal decompression", __FILE__, __LINE__);
  Expect(std::string(decoded.begin(), decoded.end()) == payload, "literal decompression payload");
  Expect(consumed == 2u + 1u + 8u + 1u, "literal decompression consumption");

  // Narrow back-reference with trailing literals.
  std::vector<std::uint8_t> backref = {0u, 0u, 0x08u, 'a', 'b', 'c', 0x03u, 0x20u, 'd', 'e', 'f', 'g', 0u};
  CT::ConversionTest::WriteU16(backref, 0u, static_cast<std::uint16_t>(backref.size() - 3u));
  ROMReader backrefReader;
  Check::CheckOk(ROMReader::Create(backref, limits, backrefReader), "backref reader", __FILE__, __LINE__);
  Check::CheckOk(CT::Conversion::DecompressAt(backrefReader, 0xC00000u, limits, decoded, consumed),
                 "backref decompression", __FILE__, __LINE__);
  Expect(std::string(decoded.begin(), decoded.end()) == "abcabcabdefg", "backref output");
  RecordReference("decompression-supported", std::string(decoded.begin(), decoded.end()));

  // Two-part continuation stream.
  std::vector<std::uint8_t> multipart(64u, 0u);
  multipart[0] = 9u;
  multipart[1] = 0u;
  multipart[2] = 0u;
  for (std::size_t item = 0; item < 8u; ++item)
    multipart[3u + item] = static_cast<std::uint8_t>('0' + item);
  const std::size_t boundary = 2u + 1u + 8u;
  multipart[boundary] = 1u;
  CT::ConversionTest::WriteU16(multipart, boundary + 1u, static_cast<std::uint16_t>(boundary + 3u + 2u));
  multipart[boundary + 3u] = 0u;
  multipart[boundary + 4u] = 'Z';
  multipart[boundary + 5u] = 0u;
  ROMReader multipartReader;
  Check::CheckOk(ROMReader::Create(multipart, limits, multipartReader), "multipart reader", __FILE__, __LINE__);
  Check::CheckOk(CT::Conversion::DecompressAt(multipartReader, 0xC00000u, limits, decoded, consumed),
                 "multipart decompression", __FILE__, __LINE__);
  Expect(std::string(decoded.begin(), decoded.end()) == "01234567Z", "multipart output");

  // Invalid distance, truncation, boundary, output limit and part limit.
  std::vector<std::uint8_t> badDistance = {3u, 0u, 1u, 0u, 0u, 0u};
  ROMReader badDistanceReader;
  Check::CheckOk(ROMReader::Create(badDistance, limits, badDistanceReader), "bad distance reader", __FILE__, __LINE__);
  Check::CheckError(CT::Conversion::DecompressAt(badDistanceReader, 0xC00000u, limits, decoded, consumed),
                    ErrorCategory::MalformedInput, "conversion.compressed_back_reference", "zero distance", __FILE__,
                    __LINE__);
  std::vector<std::uint8_t> truncatedStream(8u, 0u);
  truncatedStream[0] = 0x20u;
  ROMReader truncatedReader;
  Check::CheckOk(ROMReader::Create(truncatedStream, limits, truncatedReader), "truncated reader", __FILE__, __LINE__);
  Check::CheckError(CT::Conversion::DecompressAt(truncatedReader, 0xC00000u, limits, decoded, consumed),
                    ErrorCategory::MalformedInput, "conversion.compressed_boundary", "truncated boundary", __FILE__,
                    __LINE__);
  std::vector<std::uint8_t> tooShortStream = {0x02u, 0x00u, 0x00u};
  ROMReader tooShortReader;
  Check::CheckOk(ROMReader::Create(tooShortStream, limits, tooShortReader), "too short reader", __FILE__, __LINE__);
  Check::CheckError(CT::Conversion::DecompressAt(tooShortReader, 0xC00000u, limits, decoded, consumed),
                    ErrorCategory::MalformedInput, "conversion.compressed_truncated", "too short stream", __FILE__,
                    __LINE__);
  ConversionLimits tinyOutput = limits;
  tinyOutput.maxDecompressedBytes = 4u;
  Check::CheckError(CT::Conversion::DecompressAt(streamReader, 0xC00000u, tinyOutput, decoded, consumed),
                    ErrorCategory::ResourceExhausted, "conversion.decompressed_limit", "decompressed limit", __FILE__,
                    __LINE__);
  ConversionLimits noParts = limits;
  noParts.maxCompressedParts = 1u;
  Check::CheckError(CT::Conversion::DecompressAt(multipartReader, 0xC00000u, noParts, decoded, consumed),
                    ErrorCategory::ResourceExhausted, "conversion.compressed_part_limit", "part limit", __FILE__,
                    __LINE__);
  return failures;
}

int TestSyntheticConversion()
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
  const TestSupport::TemporaryDirectory temporary("ct_m10_converter", "synthetic");
  const std::filesystem::path imagePath = temporary.path / "input" / "synthetic.bin";
  std::filesystem::create_directories(imagePath.parent_path());
  Expect(CT::ConversionTest::WriteFile(imagePath, image.bytes), "write synthetic image");

  ConversionLimits limits;
  ConversionOutcome refused;
  const Status defaultRefused =
    CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "refused", false, limits, refused);
  Expect(!defaultRefused, "default production catalog refuses synthetic image");
  Check::CheckError(defaultRefused, ErrorCategory::Validation, "conversion.revision_unsupported",
                    "production revision refusal code", __FILE__, __LINE__);
  Expect(!std::filesystem::exists(temporary.path / "refused"), "refused conversion publishes no output");

  const std::filesystem::path firstRoot = temporary.path / "first";
  ConversionOutcome first;
  const auto startTime = std::chrono::steady_clock::now();
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, firstRoot, false, limits, first, catalog),
                 "synthetic conversion", __FILE__, __LINE__);
  const auto endTime = std::chrono::steady_clock::now();
  const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count();
  Expect(first.identification.supported, "synthetic conversion identification");
  Expect(first.resolvedContent != nullptr, "synthetic conversion resolved content");
  Expect(first.nativeIDs.count("ct.us.core:campaign.definition/us_reference") == 1u, "native campaign identity");
  Expect(first.nativeIDs.count("ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000") == 1u,
         "native dialogue identity");
  Expect(first.nativeIDs.count("ct.us.field.world_000:field.world/places_000") == 1u, "native world identity");
  Expect(first.nativeIDs.count("ct.us.battle:battle.profile/ct_us_modeled") == 1u, "native battle profile identity");
  Expect(first.nativeIDs.count("ct.us.scripts:script.definition/field_000_0020") == 1u, "native script identity");
  Expect(first.nativeIDs.count("ct.us.scripts:event.definition/field_000_0020") == 1u, "native event identity");
  Expect(first.nativeIDs.count("ct.us.presentation:presentation.visual/palette_000") == 1u, "native visual identity");
  Expect(first.nativeIDs.count("ct.us.presentation:presentation.audio/song_000") == 1u, "native song identity");
  Expect(first.nativeIDs.count("ct.us.presentation:presentation.audio/effect_000") == 1u, "native effect identity");
  Expect(first.nativeIDs.count("ct.us.presentation.font:presentation.font/us_dialogue") == 1u, "native font identity");

  const CoverageRow* places = FindRow(first.report, "field_places");
  const CoverageRow* layouts = FindRow(first.report, "field_layouts");
  const CoverageRow* exits = FindRow(first.report, "field_exits");
  const CoverageRow* chests = FindRow(first.report, "field_chests");
  const CoverageRow* texts = FindRow(first.report, "dialogue_texts");
  const CoverageRow* scripts = FindRow(first.report, "field_event_scripts");
  const CoverageRow* entries = FindRow(first.report, "field_event_entries");
  const CoverageRow* enemies = FindRow(first.report, "enemy_records");
  const CoverageRow* songs = FindRow(first.report, "audio_songs");
  const CoverageRow* effects = FindRow(first.report, "audio_effects");
  const CoverageRow* palettes = FindRow(first.report, "field_palettes");
  Expect(places != nullptr && places->converted == 512u, "synthetic places converted");
  Expect(layouts != nullptr && layouts->converted == 1u && layouts->nativeRecords == 8u, "synthetic layouts converted");
  Expect(exits != nullptr && exits->converted == 1u, "synthetic exits converted");
  Expect(chests != nullptr && chests->converted == 1u, "synthetic chests converted");
  Expect(texts != nullptr && texts->discovered == 4475u && texts->converted == 1u &&
           texts->refused + texts->unsupported == 4474u,
         "synthetic texts converted and refused");
  Expect(scripts != nullptr && scripts->discovered == 1u && scripts->converted == 1u, "synthetic scripts converted");
  Expect(entries != nullptr && entries->converted == 1u && entries->nativeRecords == 1u,
         "synthetic script entries converted");
  Expect(enemies != nullptr && enemies->converted == 256u, "synthetic enemies converted");
  Expect(songs != nullptr && songs->converted == 1u, "synthetic songs converted");
  Expect(effects != nullptr && effects->converted == 256u, "synthetic effects converted");
  Expect(palettes != nullptr && palettes->converted == 1u && palettes->nativeRecords == 1u,
         "synthetic palettes converted");
  Expect(
    HasDiagnostic(first.report, "dialogue_texts", DiagnosticCategory::KnownUnsupportedConstruct, "plain_text_subset"),
    "synthetic text unknown control diagnostic");
  Expect(
    HasDiagnostic(first.report, "enemy_loot", DiagnosticCategory::KnownUnsupportedConstruct, "loot_rewards_deferred"),
    "synthetic loot refusal diagnostic");
  Expect(first.report.artifactHashes.size() + 1u == first.outputFiles.size(), "artifact hash count matches output");

  const std::map<std::string, std::string> firstTree = ReadTree(firstRoot);
  Expect(firstTree.size() >= 18u, "synthetic output file count");
  Expect(firstTree.count("ct_us_field_world_000.ctpkg") == 1u, "synthetic field package present");
  Expect(firstTree.count("ct_us_field_world_007.ctpkg") == 1u, "synthetic final field package present");
  Expect(firstTree.count("ct_us_presentation_text_00.ctpkg") == 1u, "synthetic text package present");
  Expect(firstTree.count("scripts/field_events_00.luau") == 1u, "synthetic generated Luau present");
  Expect(firstTree.count("scripts/battle_rules.luau") == 1u, "synthetic battle rule source present");
  Expect(firstTree.count("conversion/provenance.ctprov") == 1u && firstTree.count("conversion/coverage.ctcov") == 1u &&
           firstTree.count("conversion/diagnostics.ctdiag") == 1u &&
           firstTree.count("conversion/summary.ctsummary") == 1u,
         "synthetic metadata files present");
  RecordReference("synthetic-conversion-summary", firstTree.at("conversion/summary.ctsummary"));
  RecordReference("synthetic-provenance", firstTree.at("conversion/provenance.ctprov"));
  RecordReference("synthetic-diagnostics", firstTree.at("conversion/diagnostics.ctdiag"));
  RecordReference("synthetic-coverage", firstTree.at("conversion/coverage.ctcov"));

  const std::filesystem::path secondRoot = temporary.path / "second";
  ConversionOutcome second;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, secondRoot, false, limits, second, catalog),
                 "second synthetic conversion", __FILE__, __LINE__);
  const std::map<std::string, std::string> secondTree = ReadTree(secondRoot);
  Expect(firstTree == secondTree, "deterministic synthetic conversion output");
  Expect(first.nativeIDs == second.nativeIDs, "deterministic synthetic identities");
  Expect(first.report.provenance.size() == second.report.provenance.size(), "deterministic provenance count");

  ConversionOutcome validated;
  Check::CheckOk(CT::Conversion::ValidateNativeContentRoot(firstRoot, limits, validated),
                 "validate synthetic native content", __FILE__, __LINE__);
  Expect(validated.nativeIDs == first.nativeIDs, "validated identities match conversion");
  Expect(validated.resolvedContent != nullptr && first.resolvedContent != nullptr &&
           validated.resolvedContent->SemanticFingerprint() == first.resolvedContent->SemanticFingerprint(),
         "native semantic round-trip fingerprint");

  // Parse canonical native packages back through existing authored ingestion.
  CT::ContentIO::AuthoredContentSet set;
  Check::CheckOk(CT::ContentIO::IngestAuthoredContentDirectory(firstRoot, set), "synthetic authored ingestion",
                 __FILE__, __LINE__);
  CT::Content::ContentID campaignID;
  Check::CheckOk(CT::Content::ContentID::Parse(SyntheticCampaign, campaignID), "parse campaign ID", __FILE__, __LINE__);
  std::shared_ptr<const CT::Content::ResolvedContent> resolved;
  Check::CheckOk(CT::ContentIO::ResolveAuthoredCampaign(set.catalog, campaignID, resolved),
                 "resolve synthetic campaign", __FILE__, __LINE__);
  Expect(resolved != nullptr && resolved->Revision() == validated.resolvedContent->Revision(),
         "resolved content revision round-trip");
  for (const CT::ContentIO::AuthoredContentFile& file : set.files)
  {
    std::string canonical;
    Check::CheckOk(CT::ContentIO::SerializePackageCanonical(file.package, canonical), "canonical package serialization",
                   __FILE__, __LINE__);
    CT::Content::ContentPackage reparsed;
    Check::CheckOk(CT::ContentIO::ParsePackageText(canonical, "roundtrip", reparsed), "canonical package reparse",
                   __FILE__, __LINE__);
    Expect(reparsed == file.package, "canonical package equality");
  }

  // Inspect typed native semantics.
  const CT::Content::ResolvedDefinition* textDefinition =
    FindDefinition(*resolved, "ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000");
  const auto* text = textDefinition == nullptr
                       ? nullptr
                       : std::get_if<CT::Content::PresentationTextDefinition>(&textDefinition->definition);
  Expect(text != nullptr && text->defaultText == "A\nB" && text->key == "dialogue_list00_entry0000" &&
           text->font.has_value(),
         "synthetic text semantics");
  const CT::Content::ResolvedDefinition* worldDefinition =
    FindDefinition(*resolved, "ct.us.field.world_000:field.world/places_000");
  const auto* world =
    worldDefinition == nullptr ? nullptr : std::get_if<CT::Content::FieldWorldDefinition>(&worldDefinition->definition);
  Expect(world != nullptr && world->maps.size() == 1u && world->places.size() == 64u && world->objects.size() == 1u,
         "synthetic field world structure");
  if (world != nullptr)
  {
    Expect(world->maps[0].width == 16 && world->maps[0].height == 16, "synthetic map dimensions");
    Expect(world->objects[0].name == "chest_000_000" && world->objects[0].x == 2 && world->objects[0].y == 3 &&
             world->objects[0].blocking && world->objects[0].persistent,
           "synthetic chest placement semantics");
    const CT::Content::ResolvedDefinition* placeDefinition =
      FindDefinition(*resolved, "ct.us.field.world_000:field.world/places_000");
    Expect(placeDefinition != nullptr, "synthetic world definition lookup");
    bool foundConnection = false;
    for (const CT::Content::FieldPlaceDefinition& place : world->places)
      if (place.name == "place_000" && !place.connections.empty() && place.connections[0].targetPlace == "place_001" &&
          place.connections[0].fromX == 5 && place.connections[0].fromY == 6)
        foundConnection = true;
    Expect(foundConnection, "synthetic exit connection semantics");
  }
  const CT::Content::ResolvedDefinition* battleDefinition =
    FindDefinition(*resolved, "ct.us.battle:battle.profile/ct_us_modeled");
  const auto* battleDefinitionValue =
    battleDefinition == nullptr ? nullptr
                                : std::get_if<CT::Content::BattleProfileDefinition>(&battleDefinition->definition);
  Expect(battleDefinitionValue != nullptr && battleDefinitionValue->characters.size() == 256u,
         "synthetic battle profile characters");
  if (battleDefinitionValue != nullptr && !battleDefinitionValue->characters.empty())
  {
    const CT::Content::BattleCharacterDefinition& enemy = battleDefinitionValue->characters[0];
    Expect(enemy.id.Canonical() == "ct.us.battle:battle.character/enemy_000", "synthetic enemy identity");
    bool hasHitPoints = false;
    bool hasLevel = false;
    for (const CT::Content::BattleDelta& delta : enemy.attributes)
    {
      if (delta.attribute.Canonical() == "ct.us.battle:battle.attribute/hp")
        hasHitPoints = delta.amount == 120;
      if (delta.attribute.Canonical() == "ct.us.battle:battle.attribute/level")
        hasLevel = delta.amount == 7;
    }
    Expect(hasHitPoints && hasLevel, "synthetic enemy core attributes");
  }
  const CT::Content::ResolvedDefinition* songDefinition =
    FindDefinition(*resolved, "ct.us.presentation:presentation.audio/song_000");
  const auto* song = songDefinition == nullptr
                       ? nullptr
                       : std::get_if<CT::Content::PresentationAudioDefinition>(&songDefinition->definition);
  Expect(song != nullptr && song->kind == CT::Content::PresentationAudioKind::Music &&
           song->representation == CT::Content::PresentationAudioRepresentation::Metadata && song->steps.empty(),
         "synthetic audio metadata semantics");
  const CT::Content::ResolvedDefinition* paletteDefinition =
    FindDefinition(*resolved, "ct.us.presentation:presentation.visual/palette_000");
  const auto* palette = paletteDefinition == nullptr
                          ? nullptr
                          : std::get_if<CT::Content::PresentationVisualDefinition>(&paletteDefinition->definition);
  Expect(palette != nullptr && palette->palette.size() == 15u && palette->width == 256 && palette->height == 256,
         "synthetic visual metadata semantics");
  const CT::Content::ResolvedDefinition* scriptDefinition =
    FindDefinition(*resolved, "ct.us.scripts:script.definition/field_000_0020");
  const auto* script =
    scriptDefinition == nullptr ? nullptr : std::get_if<CT::Content::ScriptDefinition>(&scriptDefinition->definition);
  Expect(script != nullptr && script->source == "scripts/field_events_00.luau" && script->entry == "field_000_0020",
         "synthetic script definition semantics");

  std::println("calibration synthetic-conversion-ms={}", elapsed / 1000);
  return failures;
}

int TestUnknownConstructsAndMalformedFamilies()
{
  ConversionLimits limits;
  ConversionOutcome outcome;
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const auto recordDiagnostics = [](const std::string& label, const ConversionReport& report)
  {
    std::string text;
    Check::CheckOk(CT::Conversion::SerializeDiagnostics(report, text), "serialize refusal diagnostics reference",
                   __FILE__, __LINE__);
    RecordReference(label, text);
  };

  // Unsupported script command in the single script function is refused with a diagnostic.
  {
    std::vector<std::uint8_t> bytes = image.bytes;
    bytes[0x380000u + 40u] = 0x42u;
    ROMReader reader;
    Check::CheckOk(ROMReader::Create(bytes, limits, reader), "script diagnostic reader", __FILE__, __LINE__);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(CT::Conversion::ExtractSemantics(reader, limits, model, report), "script diagnostic extraction",
                   __FILE__, __LINE__);
    Expect(model.scriptFunctions.empty(), "unsupported script command not converted");
    Expect(HasDiagnostic(report, "field_event_entries", DiagnosticCategory::KnownUnsupportedConstruct,
                         "supported_dialogue_ops_only"),
           "unsupported script command diagnostic");
    recordDiagnostics("unknown-construct-diagnostics", report);
  }

  // Missing text reference in script is refused.
  {
    std::vector<std::uint8_t> bytes = image.bytes;
    bytes[0x380000u + 42u] = 0x00u;
    ROMReader reader;
    Check::CheckOk(ROMReader::Create(bytes, limits, reader), "text reference reader", __FILE__, __LINE__);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(CT::Conversion::ExtractSemantics(reader, limits, model, report), "text reference extraction",
                   __FILE__, __LINE__);
    Expect(model.scriptFunctions.empty(), "missing text reference not converted");
    Expect(HasDiagnostic(report, "field_event_entries", DiagnosticCategory::UnresolvedReference, "text_list_reference"),
           "missing text list reference diagnostic");
  }

  // Text display entry outside the converted text subset is refused.
  {
    std::vector<std::uint8_t> bytes = image.bytes;
    bytes[0x380000u + 45u] = 0x01u;
    ROMReader reader;
    Check::CheckOk(ROMReader::Create(bytes, limits, reader), "text index reader", __FILE__, __LINE__);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(CT::Conversion::ExtractSemantics(reader, limits, model, report), "text index extraction", __FILE__,
                   __LINE__);
    Expect(model.scriptFunctions.empty(), "missing text index not converted");
    Expect(
      HasDiagnostic(report, "field_event_entries", DiagnosticCategory::UnresolvedReference, "text_entry_not_converted"),
      "missing text index diagnostic");
    recordDiagnostics("unresolved-text-diagnostics", report);
  }

  // Malformed layout compressed stream is diagnosed and the place layout is refused.
  {
    std::vector<std::uint8_t> bytes = image.bytes;
    // Corrupt the literal stream framing word length.
    bytes[0x300000u] = 0xFFu;
    bytes[0x300001u] = 0xFFu;
    ROMReader reader;
    Check::CheckOk(ROMReader::Create(bytes, limits, reader), "layout diagnostic reader", __FILE__, __LINE__);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(CT::Conversion::ExtractSemantics(reader, limits, model, report), "layout diagnostic extraction",
                   __FILE__, __LINE__);
    Expect(model.places.empty() || !model.places[0].valid, "malformed layout refused");
    Expect(HasDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, "layout_compression"),
           "malformed layout diagnostic");
    recordDiagnostics("malformed-layout-diagnostics", report);
  }

  // Aliased chest list marker is explicitly refused.
  {
    std::vector<std::uint8_t> bytes = image.bytes;
    bytes[0x350000u] = 0u;
    bytes[0x350001u] = 0u;
    ROMReader reader;
    Check::CheckOk(ROMReader::Create(bytes, limits, reader), "chest alias reader", __FILE__, __LINE__);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(CT::Conversion::ExtractSemantics(reader, limits, model, report), "chest alias extraction", __FILE__,
                   __LINE__);
    Expect(HasDiagnostic(report, "field_chests", DiagnosticCategory::KnownUnsupportedConstruct, "chest_alias_refused"),
           "chest alias diagnostic");
    recordDiagnostics("chest-alias-diagnostics", report);
  }
  (void)outcome;
  return failures;
}

int TestEditingRoundTripAndRuntime()
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
  const TestSupport::TemporaryDirectory temporary("ct_m10_converter", "editing");
  const std::filesystem::path imagePath = temporary.path / "input" / "synthetic.bin";
  std::filesystem::create_directories(imagePath.parent_path());
  Expect(CT::ConversionTest::WriteFile(imagePath, image.bytes), "write editing synthetic image");
  const std::filesystem::path originalRoot = temporary.path / "original";
  const std::filesystem::path editedRoot = temporary.path / "edited";
  ConversionLimits limits;
  ConversionOutcome originalOutcome;
  Check::CheckOk(
    CT::Conversion::ConvertROMToDirectory(imagePath, originalRoot, false, limits, originalOutcome, catalog),
    "editing conversion", __FILE__, __LINE__);
  CT::ContentIO::AuthoredContentSet originalSet;
  Check::CheckOk(CT::ContentIO::IngestAuthoredContentDirectory(originalRoot, originalSet), "edited source ingest",
                 __FILE__, __LINE__);
  CT::Content::ContentID campaignID;
  Check::CheckOk(CT::Content::ContentID::Parse(SyntheticCampaign, campaignID), "parse editing campaign ID", __FILE__,
                 __LINE__);
  std::shared_ptr<const CT::Content::ResolvedContent> originalResolved;
  Check::CheckOk(CT::ContentIO::ResolveAuthoredCampaign(originalSet.catalog, campaignID, originalResolved),
                 "original resolve", __FILE__, __LINE__);
  Expect(originalResolved != nullptr, "original resolved content");
  RecordReference("roundtrip-revision", originalResolved == nullptr ? "" : originalResolved->Revision());

  TestSupport::CopyTree(originalRoot, editedRoot);
  const std::filesystem::path textPath = editedRoot / "ct_us_presentation_text_00.ctpkg";
  std::string textPackage = ReadBinaryFile(textPath);
  const std::string editedTextPackage =
    TestSupport::ReplaceOnce(textPackage, "default_text \"A\\nB\"", "default_text \"Edited\\nText\"");
  Expect(!editedTextPackage.empty(), "replace synthetic text");
  CT::ConversionTest::WriteTextFile(textPath, editedTextPackage);
  const std::filesystem::path worldPath = editedRoot / "ct_us_field_world_000.ctpkg";
  std::string worldPackage = ReadBinaryFile(worldPath);
  // Replace the all-passable first row with a blocked east neighbor in place map layout 0.
  std::string worldEdited = worldPackage;
  const std::string rowLine = "  row \"................\"\n";
  const std::string blockedRow = "  row \".#..............\"\n";
  const std::size_t rowPosition = worldEdited.find(rowLine);
  Expect(rowPosition != std::string::npos, "find synthetic map row");
  worldEdited.replace(rowPosition, rowLine.size(), blockedRow);
  CT::ConversionTest::WriteTextFile(worldPath, worldEdited);

  ConversionOutcome editedOutcome;
  const Status editedStatus = CT::Conversion::ValidateNativeContentRoot(editedRoot, limits, editedOutcome);
  Check::CheckOk(editedStatus, "validate edited synthetic content", __FILE__, __LINE__);
  Expect(editedOutcome.resolvedContent != nullptr, "edited resolved content");
  Expect(originalOutcome.modifiedArtifacts.empty(), "unmodified converted content has no modified artifacts");
  Expect(editedOutcome.modifiedArtifacts.size() == 2u, "edited content reports modified artifacts");
  bool reportedEditedText = false;
  bool reportedEditedWorld = false;
  for (const CT::Conversion::ModifiedArtifact& modified : editedOutcome.modifiedArtifacts)
  {
    Expect(modified.present && modified.originalSHA256 != modified.currentSHA256,
           "modified artifact carries original and current hashes");
    if (modified.path == "ct_us_presentation_text_00.ctpkg")
    {
      reportedEditedText = true;
      std::string recorded;
      for (const auto& [relativePath, artifactHash] : originalOutcome.report.artifactHashes)
        if (relativePath == modified.path)
          recorded = artifactHash;
      const std::string currentEditedHash = CT::Conversion::CalculateSHA256(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(editedTextPackage.data()), editedTextPackage.size()));
      Expect(modified.originalSHA256 == recorded, "modified text artifact keeps original converter hash");
      Expect(modified.currentSHA256 == currentEditedHash, "modified text artifact reports current edited hash");
    }
    if (modified.path == "ct_us_field_world_000.ctpkg")
      reportedEditedWorld = true;
  }
  Expect(reportedEditedText && reportedEditedWorld, "edited artifacts named in validation report");
  Expect(ReadBinaryFile(editedRoot / "conversion/provenance.ctprov") ==
           ReadBinaryFile(originalRoot / "conversion/provenance.ctprov"),
         "author editing leaves conversion provenance bytes unchanged");
  CT::ContentIO::AuthoredContentSet editedSet;
  Check::CheckOk(CT::ContentIO::IngestAuthoredContentDirectory(editedRoot, editedSet), "edited ingest", __FILE__,
                 __LINE__);
  std::shared_ptr<const CT::Content::ResolvedContent> editedResolved;
  Check::CheckOk(CT::ContentIO::ResolveAuthoredCampaign(editedSet.catalog, campaignID, editedResolved),
                 "edited resolve", __FILE__, __LINE__);
  Expect(editedResolved != nullptr && originalResolved != nullptr &&
           editedResolved->Revision() != originalResolved->Revision(),
         "author edit changes resolved native content identity");
  const CT::Content::ResolvedDefinition* editedTextDefinition =
    editedResolved == nullptr
      ? nullptr
      : FindDefinition(*editedResolved, "ct.us.presentation.text_00:presentation.text/dialogue_list00_entry0000");
  const auto* editedText = editedTextDefinition == nullptr
                             ? nullptr
                             : std::get_if<CT::Content::PresentationTextDefinition>(&editedTextDefinition->definition);
  Expect(editedText != nullptr && editedText->defaultText == "Edited\nText",
         "author text edit visible in native model");
  const CT::Content::ResolvedDefinition* editedWorldDefinition =
    editedResolved == nullptr ? nullptr
                              : FindDefinition(*editedResolved, "ct.us.field.world_000:field.world/places_000");
  const auto* editedWorld = editedWorldDefinition == nullptr
                              ? nullptr
                              : std::get_if<CT::Content::FieldWorldDefinition>(&editedWorldDefinition->definition);
  Expect(editedWorld != nullptr && editedWorld->maps[0].rows[0][1] == '#', "author map edit visible in native model");
  Expect(!originalOutcome.report.artifactHashes.empty(), "conversion records artifact hashes");
  const std::map<std::string, std::string> editedTree = ReadTree(editedRoot);
  const std::string summary = editedTree.at("conversion/summary.ctsummary");
  RecordReference("edited-content-summary", summary);
  const std::string editedTextHash = CT::Conversion::CalculateSHA256(std::span<const std::uint8_t>(
    reinterpret_cast<const std::uint8_t*>(editedTextPackage.data()), editedTextPackage.size()));
  Expect(summary.find(editedTextHash) == std::string::npos,
         "edited text hash differs from recorded original conversion artifact hash");
  bool recordedOriginalHash = false;
  for (const auto& [relativePath, artifactHash] : originalOutcome.report.artifactHashes)
    if (relativePath == "ct_us_presentation_text_00.ctpkg" && artifactHash != editedTextHash)
      recordedOriginalHash = true;
  Expect(recordedOriginalHash, "original conversion hash differs from edited payload");

  // Existing runtime consumes the validated edited content without the source image.
  std::string originalOutput;
  const std::string originalCommand =
    ShellQuote(HeadlessPath) + " --campaign-root " + ShellQuote(originalRoot.string()) + " --campaign-id " +
    ShellQuote(std::string(SyntheticCampaign)) +
    " --seed 42 --field-move east --event converted_field_000_0020 --dump-presentation --dump-trace";
  Expect(RunCommand(originalCommand, originalOutput) == 0, "original runtime consumption");
  Expect(originalOutput.find("leader=1,0") != std::string::npos, "original runtime field movement");
  Expect(originalOutput.find("A%0AB") != std::string::npos || originalOutput.find("A\\nB") != std::string::npos,
         "original runtime text output");
  std::string editedOutput;
  const std::string editedCommand =
    ShellQuote(HeadlessPath) + " --campaign-root " + ShellQuote(editedRoot.string()) + " --campaign-id " +
    ShellQuote(std::string(SyntheticCampaign)) +
    " --seed 42 --field-move east --event converted_field_000_0020 --dump-presentation --dump-trace";
  Expect(RunCommand(editedCommand, editedOutput) == 0, "edited runtime consumption");
  Expect(editedOutput.find("leader=0,0") != std::string::npos, "edited runtime blocked movement");
  Expect(editedOutput.find("Edited%0AText") != std::string::npos ||
           editedOutput.find("Edited\\nText") != std::string::npos,
         "edited runtime text output");
  Expect(editedOutput != originalOutput, "author edit changes runtime output");
  RecordReference("runtime-original-output", originalOutput);
  RecordReference("runtime-edited-output", editedOutput);

  // Persistence boundary on converted content.
  const std::filesystem::path savePath = temporary.path / "converted.save";
  std::string persistenceOutput;
  const std::string createCommand = ShellQuote(PersistenceToolPath) + " --command create --campaign-root " +
                                    ShellQuote(originalRoot.string()) + " --campaign-id " +
                                    ShellQuote(std::string(SyntheticCampaign)) + " --seed 42 --advance 1 --out " +
                                    ShellQuote(savePath.string());
  Expect(RunCommand(createCommand, persistenceOutput) == 0, "converted persistence create");
  std::string loadOutput;
  const std::string loadCommand =
    ShellQuote(PersistenceToolPath) + " --command load --campaign-root " + ShellQuote(originalRoot.string()) +
    " --campaign-id " + ShellQuote(std::string(SyntheticCampaign)) + " --save " + ShellQuote(savePath.string());
  Expect(RunCommand(loadCommand, loadOutput) == 0, "converted persistence load");
  Expect(loadOutput.find("compatibility disposition=directly_compatible") != std::string::npos &&
           loadOutput.find("loaded lifecycle=active") != std::string::npos,
         "converted persistence load boundary");
  RecordReference("persistence-load-output", loadOutput);

  // Command-line converter reads the validated output without the source image.
  std::string cliOutput;
  const std::string validateCommand =
    ShellQuote(ConverterToolPath) + " validate --content " + ShellQuote(originalRoot.string());
  Expect(RunCommand(validateCommand, cliOutput) == 0, "converter CLI validate synthetic output");
  Expect(cliOutput.find("valid true") != std::string::npos, "converter CLI validate marker");
  Expect(cliOutput.find("authorModified false") != std::string::npos &&
           cliOutput.find("modifiedArtifacts 0") != std::string::npos,
         "converter CLI validate unmodified report");
  std::string editedCliOutput;
  Expect(RunCommand(ShellQuote(ConverterToolPath) + " validate --content " + ShellQuote(editedRoot.string()),
                    editedCliOutput) == 0,
         "converter CLI validate edited output");
  Expect(editedCliOutput.find("valid true") != std::string::npos &&
           editedCliOutput.find("authorModified true") != std::string::npos &&
           editedCliOutput.find("modifiedArtifacts 2") != std::string::npos &&
           editedCliOutput.find("modified ct_us_presentation_text_00.ctpkg ") != std::string::npos,
         "converter CLI validate reports author modifications");
  std::string provenanceOutput;
  Expect(RunCommand(ShellQuote(ConverterToolPath) + " provenance --content " + ShellQuote(originalRoot.string()),
                    provenanceOutput) == 0,
         "converter CLI provenance");
  Expect(provenanceOutput.find("records 1896") != std::string::npos ||
           provenanceOutput.find("records ") != std::string::npos,
         "converter CLI provenance marker");
  std::string coverageOutput;
  Expect(RunCommand(ShellQuote(ConverterToolPath) + " coverage --content " + ShellQuote(originalRoot.string()),
                    coverageOutput) == 0,
         "converter CLI coverage");
  Expect(coverageOutput.find("family discovered") != std::string::npos, "converter CLI coverage header");
  std::string diagnosticsOutput;
  Expect(RunCommand(ShellQuote(ConverterToolPath) + " diagnostics --content " + ShellQuote(originalRoot.string()),
                    diagnosticsOutput) == 0,
         "converter CLI diagnostics");
  Expect(diagnosticsOutput.find("diagnostics ") != std::string::npos, "converter CLI diagnostics header");
  return failures;
}

int TestProvenanceAndResolutionFailures()
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
  const TestSupport::TemporaryDirectory temporary("ct_m10_converter", "provenance");
  const std::filesystem::path imagePath = temporary.path / "input" / "synthetic.bin";
  std::filesystem::create_directories(imagePath.parent_path());
  Expect(CT::ConversionTest::WriteFile(imagePath, image.bytes), "write provenance synthetic image");
  const std::filesystem::path goodRoot = temporary.path / "good";
  ConversionLimits limits;
  ConversionOutcome good;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, goodRoot, false, limits, good, catalog),
                 "provenance base conversion", __FILE__, __LINE__);
  ConversionOutcome validation;
  Check::CheckOk(CT::Conversion::ValidateNativeContentRoot(goodRoot, limits, validation), "provenance base validate",
                 __FILE__, __LINE__);

  auto copyAndValidate = [&](const std::string& name, const std::function<bool(const std::filesystem::path&)>& mutate,
                             std::string_view expectedCode)
  {
    const std::filesystem::path root = temporary.path / name;
    TestSupport::CopyTree(goodRoot, root);
    Expect(mutate(root), std::string("mutate ") + name);
    ConversionOutcome outcome;
    const Status status = CT::Conversion::ValidateNativeContentRoot(root, limits, outcome);
    Expect(!status, std::string("mutated root refused: ") + name);
    bool foundCode = false;
    for (const CT::Core::Diagnostic& diagnostic : status.Diagnostics())
      if (diagnostic.code == expectedCode)
        foundCode = true;
    Expect(foundCode, std::string("expected failure code ") + std::string(expectedCode) + " for " + name);
    RecordReference(std::string("refusal-") + name,
                    status.Diagnostics().empty() ? std::string() : status.Diagnostics().front().code);
  };

  auto mutateProvenance = [](const std::filesystem::path& root, const std::string& oldText, const std::string& newText)
  {
    const std::filesystem::path path = root / "conversion/provenance.ctprov";
    const std::string text = ReadBinaryFile(path);
    const std::string changed = TestSupport::ReplaceOnce(text, oldText, newText);
    if (changed.empty())
      return false;
    return CT::ConversionTest::WriteTextFile(path, changed);
  };

  const std::string provenance = ReadBinaryFile(goodRoot / "conversion/provenance.ctprov");
  std::string sourceLine;
  std::string generatedLine;
  std::size_t start = 0;
  while (start < provenance.size())
  {
    const std::size_t end = provenance.find('\n', start);
    const std::string line = provenance.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (sourceLine.empty() && line.find("origin=\"source\"") != std::string::npos)
      sourceLine = line;
    if (generatedLine.empty() && line.find("origin=\"generated\"") != std::string::npos)
      generatedLine = line;
    if (end == std::string::npos)
      break;
    start = end + 1u;
  }
  Expect(!sourceLine.empty() && !generatedLine.empty(), "provenance fixture lines");
  std::string largeRangeLine = sourceLine;
  const std::size_t offsetAt = largeRangeLine.find("offset=");
  Expect(offsetAt != std::string::npos, "source line offset token");
  if (offsetAt != std::string::npos)
  {
    const std::size_t valueStart = offsetAt + 7u;
    const std::size_t valueEnd = largeRangeLine.find(' ', valueStart);
    largeRangeLine.replace(valueStart, valueEnd - valueStart, "99999999");
  }
  Expect(mutateProvenance(goodRoot, sourceLine, largeRangeLine), "mutate provenance range");
  ConversionOutcome invalidRangeOutcome;
  const Status invalidRangeStatus = CT::Conversion::ValidateNativeContentRoot(goodRoot, limits, invalidRangeOutcome);
  Expect(!invalidRangeStatus, "invalid provenance range refused");
  bool invalidRangeCode = false;
  for (const CT::Core::Diagnostic& diagnostic : invalidRangeStatus.Diagnostics())
    if (diagnostic.code == "conversion.provenance_range")
      invalidRangeCode = true;
  Expect(invalidRangeCode, "invalid provenance range code");
  RecordReference("refusal-invalid-provenance-range", invalidRangeStatus.Diagnostics().empty()
                                                        ? std::string()
                                                        : invalidRangeStatus.Diagnostics().front().code);

  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, goodRoot, true, limits, good, catalog),
                 "restore good root", __FILE__, __LINE__);

  copyAndValidate(
    "missing-provenance",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/provenance.ctprov";
      const std::string text = ReadBinaryFile(path);
      std::string changed;
      start = 0;
      bool removed = false;
      while (start < text.size())
      {
        const std::size_t end = text.find('\n', start);
        const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!removed && line.find("native=\"ct.us.core:campaign.definition/us_reference\"") != std::string::npos)
          removed = true;
        else
        {
          changed += line;
          if (end != std::string::npos)
            changed += '\n';
        }
        if (end == std::string::npos)
          break;
        start = end + 1u;
      }
      return removed && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "conversion.provenance_missing");

  copyAndValidate(
    "generated-source-range",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/provenance.ctprov";
      const std::string text = ReadBinaryFile(path);
      std::string line = generatedLine;
      const std::size_t at = line.find("has_range=0");
      if (at == std::string::npos)
        return false;
      line.replace(at, 11u, "has_range=1");
      const std::size_t familyAt = line.find("source_family=\"\"");
      if (familyAt != std::string::npos)
        line.replace(familyAt, 16u, "source_family=\"field_place\"");
      const std::string changed = TestSupport::ReplaceOnce(text, generatedLine, line);
      return !changed.empty() && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "conversion.provenance_generated_source");

  copyAndValidate(
    "missing-resolution-reference",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "ct_us_presentation_text_00.ctpkg";
      const std::string text = ReadBinaryFile(path);
      const std::string changed =
        TestSupport::ReplaceOnce(text, "font ct.us.presentation.font:presentation.font/us_dialogue",
                                 "font ct.us.presentation.font:presentation.font/missing_font");
      return !changed.empty() && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "content.reference_unresolved");

  copyAndValidate(
    "duplicate-native-package",
    [&](const std::filesystem::path& root)
    {
      return CT::ConversionTest::WriteTextFile(root / "duplicate_font.ctpkg",
                                               ReadBinaryFile(root / "ct_us_presentation_font.ctpkg"));
    },
    "content.duplicate_package");

  copyAndValidate(
    "malformed-metadata",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/provenance.ctprov";
      const std::string text = ReadBinaryFile(path);
      return CT::ConversionTest::WriteTextFile(path, "unsupported-header\n");
    },
    "conversion.provenance_format");

  // Added bad coverage counts fail consistency validation.
  copyAndValidate(
    "invalid-coverage",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/coverage.ctcov";
      const std::string text = ReadBinaryFile(path);
      const std::string changed =
        TestSupport::ReplaceOnce(text,
                                 "family name=\"dialogue_texts\" discovered=4475 examined=4475 supported=1 converted=1 "
                                 "refused=0 unsupported=4474",
                                 "family name=\"dialogue_texts\" discovered=4475 examined=4475 supported=1 converted=3 "
                                 "refused=0 unsupported=4474");
      return !changed.empty() && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "conversion.coverage_inconsistent");

  const auto rejectSummaryMutation = [&](const std::string& name,
                                         const std::function<bool(const std::filesystem::path&)>& mutate,
                                         std::string_view expectedCode)
  {
    const std::filesystem::path root = temporary.path / name;
    TestSupport::CopyTree(goodRoot, root);
    Expect(mutate(root), std::string("mutate ") + name);
    ConversionOutcome outcome;
    const Status status = CT::Conversion::ValidateNativeContentRoot(root, limits, outcome);
    Expect(!status, std::string("mutated summary root refused: ") + name);
    bool foundCode = false;
    for (const CT::Core::Diagnostic& diagnostic : status.Diagnostics())
      if (diagnostic.code == expectedCode)
        foundCode = true;
    Expect(foundCode, std::string("expected summary failure code ") + std::string(expectedCode) + " for " + name);
  };
  rejectSummaryMutation(
    "missing-summary",
    [](const std::filesystem::path& root)
    {
      std::error_code error;
      return std::filesystem::remove(root / "conversion/summary.ctsummary", error) && !error;
    },
    "conversion.metadata_missing");
  rejectSummaryMutation(
    "malformed-summary", [](const std::filesystem::path& root)
    { return CT::ConversionTest::WriteTextFile(root / "conversion/summary.ctsummary", "bad-header\n"); },
    "conversion.summary_format");
  rejectSummaryMutation(
    "summary-revision-mismatch",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/summary.ctsummary";
      const std::string text = ReadBinaryFile(path);
      const std::string changed = TestSupport::ReplaceOnce(text, "revision=\"" + image.digest + "\"",
                                                           "revision=\"" + std::string(64u, '0') + "\"");
      return !changed.empty() && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "conversion.summary_revision_mismatch");
  rejectSummaryMutation(
    "summary-unsafe-path",
    [&](const std::filesystem::path& root)
    {
      const std::filesystem::path path = root / "conversion/summary.ctsummary";
      const std::string text = ReadBinaryFile(path);
      const std::string changed = TestSupport::ReplaceOnce(text, "\nartifact \"", "\nartifact \"../");
      return !changed.empty() && CT::ConversionTest::WriteTextFile(path, changed);
    },
    "conversion.summary_format");
  return failures;
}

int TestLayoutStructuralValidation()
{
  ConversionLimits limits;
  const std::size_t cells = 256u;
  const auto makeLiterals = [&](std::size_t count, std::uint8_t first, std::uint8_t second, std::uint8_t third)
  {
    std::vector<std::uint8_t> ground;
    ground.reserve(count * 3u);
    for (std::size_t cell = 0; cell < count; ++cell)
      AppendLiteral(ground, first, second, third);
    return ground;
  };
  {
    const std::vector<std::uint8_t> ground = makeLiterals(cells, 0u, 0u, 1u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report),
                   "layout exact cell count extraction", __FILE__, __LINE__);
    Expect(model.layouts.size() > 0u && model.layouts[0].valid, "layout exact cell count valid");
    Expect(model.layouts[0].groundProperties.size() == cells, "layout exact cell count retains every cell");
    Expect(model.layouts[0].unsupportedGroundCells == 0u, "layout exact cell count fully supported");
    const CoverageRow* row = FindRow(report, "field_layouts");
    Expect(row != nullptr && row->discovered == 1u && row->examined == 1u && row->supported == 1u &&
             row->converted == 1u && row->refused == 0u && row->unsupported == 0u,
           "layout exact cell count coverage");
    Expect(!HasDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, ""),
           "layout exact cell count has no layout diagnostic");
  }
  {
    std::vector<std::uint8_t> ground;
    AppendRun(ground, 0u, 0u, 1u, 0u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report), "layout single run extraction",
                   __FILE__, __LINE__);
    Expect(model.layouts[0].valid && model.layouts[0].groundProperties.size() == cells,
           "layout single run zero byte count means 256 cells");
    Expect(model.layouts[0].rows.size() == 16u && model.layouts[0].rows[0] == std::string(16u, '.'),
           "layout single run conservative rows");
    const CoverageRow* row = FindRow(report, "field_layouts");
    Expect(row != nullptr && row->converted == 1u && row->refused == 0u, "layout single run coverage");
  }
  {
    std::vector<std::uint8_t> ground;
    AppendRun(ground, 0u, 0u, 1u, 100u);
    AppendRun(ground, 0u, 0u, 1u, 156u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report), "layout multi run extraction",
                   __FILE__, __LINE__);
    Expect(model.layouts[0].valid && model.layouts[0].groundProperties.size() == cells,
           "layout multi run exact cell count");
    std::vector<std::uint8_t> maxGround;
    AppendRun(maxGround, 0u, 0u, 1u, 255u);
    AppendLiteral(maxGround, 0u, 0u, 1u);
    SemanticModel maxModel;
    ConversionReport maxReport;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, maxGround), limits, maxModel, maxReport),
                   "layout maximum explicit run extraction", __FILE__, __LINE__);
    Expect(maxModel.layouts[0].valid && maxModel.layouts[0].groundProperties.size() == cells,
           "layout maximum explicit run length 255 plus literal");
  }
  {
    std::vector<std::uint8_t> ground;
    AppendRun(ground, 0u, 0u, 1u, 200u);
    AppendRun(ground, 0u, 0u, 1u, 100u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report), "layout overlong extraction",
                   __FILE__, __LINE__);
    Expect(!model.layouts.empty() && !model.layouts[0].valid, "layout overlong run refused");
    const DiagnosticEntry* diagnostic =
      FindDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, "layout_ground_overlong");
    Expect(diagnostic != nullptr && diagnostic->record == "layout_000" && diagnostic->refused,
           "layout overlong diagnostic identifies source record");
    const CoverageRow* row = FindRow(report, "field_layouts");
    Expect(row != nullptr && row->supported == 0u && row->converted == 0u && row->refused == 1u &&
             row->unsupported == 0u,
           "layout overlong coverage classification");
    Expect(!model.places.empty() && !model.places[0].valid, "layout overlong dependent place invalid");
    const CoverageRow* placesRow = FindRow(report, "field_places");
    Expect(placesRow != nullptr && placesRow->supported == 0u && placesRow->converted == 0u &&
             placesRow->refused == 0u && placesRow->unsupported == 512u,
           "layout overlong dependent place classification");
  }
  {
    std::vector<std::uint8_t> ground;
    AppendRun(ground, 0u, 0u, 1u, 200u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report), "layout incomplete extraction",
                   __FILE__, __LINE__);
    Expect(!model.layouts[0].valid, "layout incomplete cell count refused");
    Expect(FindDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, "layout_ground_incomplete") !=
             nullptr,
           "layout incomplete diagnostic");
    const CoverageRow* row = FindRow(report, "field_layouts");
    Expect(row != nullptr && row->refused == 1u && row->converted == 0u, "layout incomplete coverage");
  }
  {
    std::vector<std::uint8_t> truncatedTriple;
    AppendLiteral(truncatedTriple, 0u, 0u, 1u);
    truncatedTriple.push_back(0u);
    truncatedTriple.push_back(0u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, truncatedTriple), limits, model, report),
                   "layout truncated triple extraction", __FILE__, __LINE__);
    Expect(!model.layouts[0].valid && FindDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput,
                                                     "layout_ground_truncated") != nullptr,
           "layout truncated triple refused with diagnostic");
    std::vector<std::uint8_t> truncatedRun = {0x80u, 0u, 1u};
    SemanticModel runModel;
    ConversionReport runReport;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, truncatedRun), limits, runModel, runReport),
                   "layout truncated run extraction", __FILE__, __LINE__);
    Expect(!runModel.layouts[0].valid && FindDiagnostic(runReport, "field_layouts", DiagnosticCategory::MalformedInput,
                                                        "layout_ground_truncated") != nullptr,
           "layout truncated run length refused with diagnostic");
  }
  {
    std::vector<std::uint8_t> ground = makeLiterals(cells, 0u, 0u, 1u);
    ground.push_back(0u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report), "layout trailing extraction",
                   __FILE__, __LINE__);
    Expect(!model.layouts[0].valid && FindDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput,
                                                     "layout_ground_trailing") != nullptr,
           "layout unexpected trailing data refused with diagnostic");
  }
  {
    const std::vector<std::uint8_t> shortLayers(8u, 0u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(shortLayers, limits, model, report), "layout short layer data extraction", __FILE__,
                   __LINE__);
    Expect(!model.layouts[0].valid &&
             FindDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, "layout_layers") != nullptr,
           "layout short layer data refused with diagnostic");
    std::vector<std::uint8_t> maxDimensions;
    for (std::size_t run = 0; run < 16u; ++run)
      AppendRun(maxDimensions, 0u, 0u, 1u, 0u);
    SemanticModel maxModel;
    ConversionReport maxReport;
    Check::CheckOk(ExtractLayout(BuildLayout(0xFFu, 0u, maxDimensions), limits, maxModel, maxReport),
                   "layout maximum dimensions extraction", __FILE__, __LINE__);
    Expect(maxModel.layouts[0].valid && maxModel.layouts[0].width == 64u && maxModel.layouts[0].height == 64u &&
             maxModel.layouts[0].groundProperties.size() == 4096u,
           "layout maximum encoded dimensions 64x64 valid");
  }
  {
    std::vector<std::uint8_t> ground;
    AppendRun(ground, 0u, 0u, 1u, 0u);
    ConversionLimits tight = limits;
    tight.maxDecompressedBytes = 512u;
    SemanticModel model;
    ConversionReport report;
    const Status status = ExtractLayout(BuildLayout(0u, 0u, ground), tight, model, report);
    Check::CheckError(status, ErrorCategory::ResourceExhausted, "conversion.decompressed_limit",
                      "layout resource limit exhaustion", __FILE__, __LINE__);
  }
  {
    std::vector<std::uint8_t> ground = makeLiterals(255u, 0u, 0u, 1u);
    AppendLiteral(ground, 0x08u, 0u, 1u);
    SemanticModel model;
    ConversionReport report;
    Check::CheckOk(ExtractLayout(BuildLayout(0u, 0u, ground), limits, model, report),
                   "layout unsupported collision extraction", __FILE__, __LINE__);
    Expect(model.layouts[0].valid, "layout with unsupported collision cell remains structurally valid");
    Expect(model.layouts[0].unsupportedGroundCells == 1u, "layout unsupported collision cell counted");
    Expect(model.layouts[0].rows[15][15] == '#' && model.layouts[0].rows[0][0] == '.',
           "layout unsupported collision cell conservatively blocked");
    Expect(!model.places.empty() && model.places[0].valid && model.places[0].passable,
           "layout valid unsupported semantics retains place");
    const CoverageRow* row = FindRow(report, "field_layouts");
    Expect(row != nullptr && row->converted == 1u && row->refused == 0u, "layout unsupported semantics coverage");
    Expect(!HasDiagnostic(report, "field_layouts", DiagnosticCategory::MalformedInput, ""),
           "layout unsupported collision semantics is not malformed");
  }
  return failures;
}

int TestPublicationFaultInjection()
{
  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
  const TestSupport::TemporaryDirectory temporary("ct_m10_converter", "publication_faults");
  const std::filesystem::path imagePath = temporary.path / "input" / "synthetic.bin";
  std::filesystem::create_directories(imagePath.parent_path());
  Expect(CT::ConversionTest::WriteFile(imagePath, image.bytes), "write publication fault image");
  ConversionLimits limits;
  const std::filesystem::path baselineRoot = temporary.path / "baseline";
  ConversionOutcome baseline;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, baselineRoot, false, limits, baseline, catalog),
                 "publication fault baseline conversion", __FILE__, __LINE__);
  Expect(baseline.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
           baseline.publication.newArtifactPublished && baseline.publication.cleanupComplete &&
           !baseline.publication.previousRecoverable,
         "baseline publication result");
  const std::map<std::string, std::string> baselineTree = ReadTree(baselineRoot);

  const auto convert = [&](const std::filesystem::path& destination, bool replace,
                           CT::Conversion::ConversionFault fault, ConversionOutcome& outcome) -> Status
  {
    CT::Conversion::ConversionFaultInjector injector;
    injector.faults = {fault};
    return CT::Conversion::ConvertROMToDirectory(imagePath, destination, replace, limits, outcome, catalog, injector);
  };
  const auto prepare = [&](const std::string& name)
  {
    const std::filesystem::path destination = temporary.path / name;
    TestSupport::CopyTree(baselineRoot, destination);
    CT::ConversionTest::WriteTextFile(destination / "author_note.txt", "author edit");
    return destination;
  };

  {
    const std::filesystem::path destination = prepare("refused-existing");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, false, CT::Conversion::ConversionFault::None, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.output_exists", "publication refusal", __FILE__,
                      __LINE__);
    Expect(outcome.publication.disposition == CT::Conversion::ConverterPublicationDisposition::RefusedBeforeStaging &&
             !outcome.publication.newArtifactPublished && outcome.publication.previousAtDestination &&
             outcome.publication.previousRecoverable && outcome.publication.cleanupComplete &&
             outcome.publication.recoverableBackupPath.empty() && !outcome.publication.recoveryRecommended,
           "refusal reports existing destination preserved");
    Expect(ReadTree(destination) == before, "refusal preserves author-modified destination");
  }
  {
    const std::filesystem::path destination = prepare("invalid-staged-data");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::InvalidStagedData, outcome);
    Expect(!status, "invalid staged artifact refused");
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedBeforeDestinationModified &&
             !outcome.publication.newArtifactPublished && outcome.publication.previousAtDestination &&
             outcome.publication.previousRecoverable && outcome.publication.cleanupComplete &&
             !outcome.publication.stagingArtifactsRemain && outcome.publication.stagingPath.empty(),
           "invalid staging reports destination unchanged");
    Expect(ReadTree(destination) == before, "invalid staging leaves existing destination untouched");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("staging-create-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::StagingCreate, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.staging_failed", "staging create failure", __FILE__,
                      __LINE__);
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedBeforeDestinationModified &&
             outcome.publication.previousAtDestination && outcome.publication.previousRecoverable &&
             !outcome.publication.newArtifactPublished && outcome.publication.cleanupComplete,
           "staging create failure reports prior destination");
    Expect(ReadTree(destination) == before, "staging create failure preserves destination");
  }
  {
    const std::filesystem::path destination = prepare("validation-limit-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionLimits oneDefinition = limits;
    oneDefinition.maxNativeDefinitionsTotal = 1u;
    ConversionOutcome outcome;
    const Status status =
      CT::Conversion::ConvertROMToDirectory(imagePath, destination, true, oneDefinition, outcome, catalog);
    Check::CheckError(status, ErrorCategory::ResourceExhausted, "conversion.native_total_limit",
                      "validation failure before publication", __FILE__, __LINE__);
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedBeforeDestinationModified &&
             outcome.publication.previousAtDestination && outcome.publication.previousRecoverable &&
             !outcome.publication.newArtifactPublished && outcome.publication.cleanupComplete,
           "validation failure reports destination unchanged");
    Expect(ReadTree(destination) == before, "validation failure preserves destination");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("backup-rename-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::BackupRename, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.backup_rename_failed", "backup rename failure",
                      __FILE__, __LINE__);
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedBeforeDestinationModified &&
             outcome.publication.previousAtDestination && outcome.publication.previousRecoverable &&
             !outcome.publication.newArtifactPublished && outcome.publication.recoverableBackupPath.empty() &&
             outcome.publication.cleanupComplete && !outcome.publication.previousMoved,
           "backup rename failure reports destination untouched");
    Expect(ReadTree(destination) == before, "backup rename failure preserves destination");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("publish-failure-restored");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::PublishRename, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.publish_failed", "publication rename failure",
                      __FILE__, __LINE__);
    Expect(outcome.publication.disposition == CT::Conversion::ConverterPublicationDisposition::FailedPreviousRestored &&
             !outcome.publication.newArtifactPublished && outcome.publication.previousMoved &&
             outcome.publication.previousRestored && outcome.publication.previousAtDestination &&
             outcome.publication.previousRecoverable && outcome.publication.recoverableBackupPath.empty() &&
             !outcome.publication.recoveryRecommended && outcome.publication.cleanupComplete &&
             !outcome.publication.stagingArtifactsRemain,
           "publication failure reports restored previous artifact");
    Expect(ReadTree(destination) == before, "successful restoration restores exact previous tree");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("restore-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::RestoreRename, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.restore_failed", "restoration failure", __FILE__,
                      __LINE__);
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedPreviousNotRestored &&
             !outcome.publication.newArtifactPublished && outcome.publication.previousMoved &&
             !outcome.publication.previousRestored && !outcome.publication.previousAtDestination &&
             outcome.publication.previousRecoverable && outcome.publication.recoveryRecommended &&
             outcome.publication.cleanupComplete && !outcome.publication.stagingArtifactsRemain,
           "failed restoration reports recoverable backup");
    const std::filesystem::path backupPath = outcome.publication.recoverableBackupPath;
    Expect(!backupPath.empty() && std::filesystem::exists(backupPath) && ReadTree(backupPath) == before,
           "failed restoration preserves previous artifact at reported backup path");
    Expect(!std::filesystem::exists(destination), "failed restoration leaves destination unpublished");
    ConversionOutcome retry;
    const Status retryStatus = convert(destination, true, CT::Conversion::ConversionFault::None, retry);
    Check::CheckError(retryStatus, ErrorCategory::Refused, "conversion.recovery_required", "retry refusal", __FILE__,
                      __LINE__);
    Expect(retry.publication.disposition == CT::Conversion::ConverterPublicationDisposition::RefusedBeforeStaging &&
             retry.publication.previousRecoverable && !retry.publication.previousAtDestination &&
             retry.publication.recoverableBackupPath == backupPath && retry.publication.recoveryRecommended &&
             !retry.publication.newArtifactPublished,
           "retry refusal reports recoverable backup path");
    Expect(std::filesystem::exists(backupPath) && ReadTree(backupPath) == before &&
             !std::filesystem::exists(destination),
           "retry refusal preserves recoverable backup");
    std::filesystem::rename(backupPath, destination);
    Expect(ReadTree(destination) == before, "manual restoration recovers previous artifact");
    ConversionOutcome recovered;
    Check::CheckOk(convert(destination, true, CT::Conversion::ConversionFault::None, recovered),
                   "conversion after manual recovery", __FILE__, __LINE__);
    Expect(recovered.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
             ReadTree(destination) == baselineTree,
           "authorized replacement after recovery publishes clean tree");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("cleanup-backup-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    ConversionOutcome outcome;
    const Status status = convert(destination, true, CT::Conversion::ConversionFault::CleanupBackup, outcome);
    Check::CheckError(status, ErrorCategory::Refused, "conversion.cleanup_failed", "backup cleanup failure", __FILE__,
                      __LINE__);
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::PublishedCleanupIncomplete &&
             outcome.publication.newArtifactPublished && outcome.publication.previousMoved &&
             !outcome.publication.previousAtDestination && outcome.publication.previousRecoverable &&
             !outcome.publication.cleanupComplete && outcome.publication.recoveryRecommended &&
             !outcome.publication.stagingArtifactsRemain,
           "published cleanup failure reports new artifact and remaining backup");
    const std::filesystem::path backupPath = outcome.publication.recoverableBackupPath;
    Expect(!backupPath.empty() && std::filesystem::exists(backupPath) && ReadTree(backupPath) == before,
           "cleanup failure preserves previous artifact backup");
    Expect(ReadTree(destination) == baselineTree, "cleanup failure leaves published new artifact in place");
    ConversionOutcome retry;
    const Status retryStatus = convert(destination, true, CT::Conversion::ConversionFault::None, retry);
    Check::CheckError(retryStatus, ErrorCategory::Refused, "conversion.recovery_required",
                      "retry refusal after cleanup failure", __FILE__, __LINE__);
    Expect(retry.publication.recoverableBackupPath == backupPath, "cleanup retry reports same backup path");
    std::error_code removeError;
    std::filesystem::remove_all(backupPath, removeError);
    Expect(!removeError && !std::filesystem::exists(backupPath), "remove acknowledged cleanup backup");
    ConversionOutcome afterCleanup;
    Check::CheckOk(convert(destination, true, CT::Conversion::ConversionFault::None, afterCleanup),
                   "conversion after backup cleanup", __FILE__, __LINE__);
    Expect(afterCleanup.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
             afterCleanup.publication.cleanupComplete && ReadTree(destination) == baselineTree,
           "replacement succeeds after backup removal");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("cleanup-staging-failure");
    const std::map<std::string, std::string> before = ReadTree(destination);
    CT::Conversion::ConversionFaultInjector injector;
    injector.faults = {CT::Conversion::ConversionFault::InvalidStagedData,
                       CT::Conversion::ConversionFault::CleanupStaging};
    ConversionOutcome outcome;
    const Status status =
      CT::Conversion::ConvertROMToDirectory(imagePath, destination, true, limits, outcome, catalog, injector);
    Expect(!status, "staging cleanup failure refusal");
    Expect(outcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::FailedBeforeDestinationModified &&
             outcome.publication.stagingArtifactsRemain && !outcome.publication.stagingPath.empty() &&
             std::filesystem::exists(outcome.publication.stagingPath) && !outcome.publication.cleanupComplete &&
             outcome.publication.recoveryRecommended && outcome.publication.previousAtDestination &&
             outcome.publication.previousRecoverable && !outcome.publication.newArtifactPublished,
           "staging cleanup failure reports remaining staging path");
    Expect(ReadTree(destination) == before, "staging cleanup failure preserves destination");
    std::error_code removeError;
    std::filesystem::remove_all(outcome.publication.stagingPath, removeError);
    Expect(!removeError, "remove acknowledged staging path");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::filesystem::path destination = prepare("authorized-replacement");
    ConversionOutcome outcome;
    Check::CheckOk(convert(destination, true, CT::Conversion::ConversionFault::None, outcome),
                   "authorized replacement success", __FILE__, __LINE__);
    Expect(outcome.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
             outcome.publication.newArtifactPublished && outcome.publication.previousMoved &&
             !outcome.publication.previousAtDestination && !outcome.publication.previousRecoverable &&
             outcome.publication.recoverableBackupPath.empty() && outcome.publication.cleanupComplete &&
             outcome.publication.stagingPath.empty(),
           "authorized replacement publication result");
    Expect(ReadTree(destination) == baselineTree, "authorized replacement publishes validated tree");
    ExpectNoTemporaryArtifacts(temporary.path);
  }
  {
    const std::string otherToken = DestinationTokenFor("unrelated_destination");
    const std::filesystem::path unrelatedBackup = temporary.path / (".ctconvert-backup-999999-0-" + otherToken);
    std::filesystem::create_directories(unrelatedBackup);
    CT::ConversionTest::WriteTextFile(unrelatedBackup / "keep.txt", "keep");
    const std::filesystem::path destination = temporary.path / "collision-fresh";
    ConversionOutcome outcome;
    Check::CheckOk(convert(destination, false, CT::Conversion::ConversionFault::None, outcome),
                   "conversion with unrelated backup collision", __FILE__, __LINE__);
    Expect(outcome.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
             ReadTree(destination) == baselineTree,
           "unrelated backup collision does not block conversion");
    Expect(std::filesystem::exists(unrelatedBackup / "keep.txt"), "unrelated backup directory preserved");
    std::filesystem::remove_all(unrelatedBackup);
  }
  {
    const std::filesystem::path fileDestination = temporary.path / "unsafe-file";
    CT::ConversionTest::WriteTextFile(fileDestination, "keep");
    ConversionOutcome fileOutcome;
    Expect(!convert(fileDestination, false, CT::Conversion::ConversionFault::None, fileOutcome),
           "file destination refused");
    Expect(fileOutcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::RefusedBeforeStaging &&
             !fileOutcome.publication.previousAtDestination && !fileOutcome.publication.previousRecoverable &&
             ReadBinaryFile(fileDestination) == "keep",
           "file destination refusal publication state");
    const std::filesystem::path symlinkDestination = temporary.path / "unsafe-symlink";
    std::filesystem::create_directory_symlink(baselineRoot, symlinkDestination);
    ConversionOutcome symlinkOutcome;
    Expect(!convert(symlinkDestination, true, CT::Conversion::ConversionFault::None, symlinkOutcome),
           "symlink destination refused");
    Expect(symlinkOutcome.publication.disposition ==
               CT::Conversion::ConverterPublicationDisposition::RefusedBeforeStaging &&
             !symlinkOutcome.publication.newArtifactPublished && !symlinkOutcome.publication.previousAtDestination,
           "symlink destination refusal publication state");
  }
  return failures;
}

int TestPublicationAndLimits()
{
  Expect(IsSafeOutputRelativePath("conversion/provenance.ctprov"), "safe relative path");
  Expect(!IsSafeOutputRelativePath("../escape.ctpkg"), "parent traversal refused");
  Expect(!IsSafeOutputRelativePath("/absolute.ctpkg"), "absolute path refused");
  Expect(!IsSafeOutputRelativePath("a//b.ctpkg"), "empty component refused");
  Expect(!IsSafeOutputRelativePath("a/./b.ctpkg"), "dot component refused");
  Expect(!IsSafeOutputRelativePath("a\\b.ctpkg"), "backslash path refused");
  Expect(!IsSafeOutputRelativePath("a/../b.ctpkg"), "nested traversal refused");
  Expect(!IsSafeOutputRelativePath(""), "empty path refused");
  Expect(!IsSafeOutputRelativePath(std::string(129u, 'a')), "long path refused");

  const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
  const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
  const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
  const TestSupport::TemporaryDirectory temporary("ct_m10_converter", "publish");
  const std::filesystem::path imagePath = temporary.path / "input" / "synthetic.bin";
  std::filesystem::create_directories(imagePath.parent_path());
  Expect(CT::ConversionTest::WriteFile(imagePath, image.bytes), "write publication synthetic image");
  ConversionLimits limits;
  const std::filesystem::path outputPath = temporary.path / "out";
  ConversionOutcome first;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, outputPath, false, limits, first, catalog),
                 "publication first conversion", __FILE__, __LINE__);
  const std::map<std::string, std::string> firstTree = ReadTree(outputPath);

  ConversionOutcome collision;
  const Status collisionStatus =
    CT::Conversion::ConvertROMToDirectory(imagePath, outputPath, false, limits, collision, catalog);
  Check::CheckError(collisionStatus, ErrorCategory::Refused, "conversion.output_exists", "existing output collision",
                    __FILE__, __LINE__);
  Expect(collision.publication.disposition == CT::Conversion::ConverterPublicationDisposition::RefusedBeforeStaging &&
           !collision.publication.newArtifactPublished && collision.publication.previousAtDestination &&
           collision.publication.previousRecoverable && collision.publication.cleanupComplete,
         "collision publication state reports preserved destination");
  Expect(first.publication.disposition == CT::Conversion::ConverterPublicationDisposition::Published &&
           first.publication.newArtifactPublished && first.publication.cleanupComplete,
         "first conversion publication state");
  Expect(ReadTree(outputPath) == firstTree, "collision leaves existing output unchanged");
  Expect(!std::filesystem::exists(temporary.path / "out" / ".ctconvert-stage"), "no stage leaked");

  // Existing regular file destination is rejected and left untouched.
  const std::filesystem::path fileDestination = temporary.path / "destination_file";
  CT::ConversionTest::WriteTextFile(fileDestination, "keep");
  ConversionOutcome fileOutcome;
  Expect(!CT::Conversion::ConvertROMToDirectory(imagePath, fileDestination, false, limits, fileOutcome, catalog),
         "regular file destination refused");
  Expect(ReadBinaryFile(fileDestination) == "keep", "regular file destination unchanged");

  // Destination inside a repository worktree is refused.
  const std::filesystem::path repository = temporary.path / "repo";
  std::filesystem::create_directories(repository / ".git");
  ConversionOutcome repoOutcome;
  const Status repoStatus =
    CT::Conversion::ConvertROMToDirectory(imagePath, repository / "converted", false, limits, repoOutcome, catalog);
  Check::CheckError(repoStatus, ErrorCategory::Refused, "conversion.destination_in_repository",
                    "repository destination refused", __FILE__, __LINE__);

  // Destination containing or sharing the source image directory is refused.
  const std::filesystem::path inputDirectory = temporary.path / "roms";
  std::filesystem::create_directories(inputDirectory);
  const std::filesystem::path inputPath = inputDirectory / "input.bin";
  Expect(CT::ConversionTest::WriteFile(inputPath, image.bytes), "write local input");
  ConversionOutcome containingOutcome;
  const Status containingStatus =
    CT::Conversion::ConvertROMToDirectory(inputPath, temporary.path, false, limits, containingOutcome, catalog);
  Check::CheckError(containingStatus, ErrorCategory::Refused, "conversion.destination_contains_input",
                    "destination containing source directory refused", __FILE__, __LINE__);
  ConversionOutcome sameDirectoryOutcome;
  const Status sameDirectoryStatus =
    CT::Conversion::ConvertROMToDirectory(inputPath, inputDirectory, false, limits, sameDirectoryOutcome, catalog);
  Check::CheckError(sameDirectoryStatus, ErrorCategory::Refused, "conversion.destination_contains_input",
                    "destination equal to source directory refused", __FILE__, __LINE__);

  // Symlink output path is refused.
  const std::filesystem::path symlinkDestination = temporary.path / "symlink_out";
  std::filesystem::create_directory_symlink(outputPath, symlinkDestination);
  ConversionOutcome symlinkOutcome;
  Expect(!CT::Conversion::ConvertROMToDirectory(imagePath, symlinkDestination, true, limits, symlinkOutcome, catalog),
         "symlink destination refused");

  // Staging retry ignores a stale stage directory and never promotes it.
  const std::filesystem::path staleStage =
    temporary.path / (".ctconvert-stage-" + std::to_string(static_cast<long long>(::getpid())) + "-0");
  std::filesystem::create_directories(staleStage);
  CT::ConversionTest::WriteTextFile(staleStage / "stale.txt", "stale");
  const std::filesystem::path retryOutput = temporary.path / "retry_out";
  ConversionOutcome retry;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, retryOutput, false, limits, retry, catalog),
                 "staging retry conversion", __FILE__, __LINE__);
  Expect(std::filesystem::exists(staleStage / "stale.txt"), "stale stage preserved but not promoted");
  Expect(!std::filesystem::exists(retryOutput / "stale.txt"), "stale stage not published");
  Expect(ReadTree(retryOutput) == firstTree, "retry output matches clean conversion");

  // Replacement publishes the new validated tree and removes its backup.
  CT::ConversionTest::WriteTextFile(outputPath / "user_note.txt", "old");
  ConversionOutcome replacement;
  Check::CheckOk(CT::Conversion::ConvertROMToDirectory(imagePath, outputPath, true, limits, replacement, catalog),
                 "replacement conversion", __FILE__, __LINE__);
  Expect(!std::filesystem::exists(outputPath / "user_note.txt"), "replacement removes old tree");
  Expect(ReadTree(outputPath) == firstTree, "replacement matches clean tree");
  for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(temporary.path))
    Expect(entry.path().filename().string().find(".ctconvert-backup-") == std::string::npos,
           "no backup directory left behind");

  // Failed conversion leaves no destination and no newly created staging directory.
  std::string resourceCodes;
  const auto recordResourceFailure = [&](const Status& status)
  {
    Check::Check(!status && !status.Diagnostics().empty(), "resource refusal carries diagnostic", __FILE__, __LINE__);
    if (!status.Diagnostics().empty())
      resourceCodes += status.Diagnostics().front().code + "\n";
  };
  ConversionLimits impossible = limits;
  impossible.maxNativeDefinitionsTotal = 1u;
  const std::filesystem::path failedOutput = temporary.path / "failed_out";
  ConversionOutcome failed;
  const Status failedStatus =
    CT::Conversion::ConvertROMToDirectory(imagePath, failedOutput, false, impossible, failed, catalog);
  Check::CheckError(failedStatus, ErrorCategory::ResourceExhausted, "conversion.native_total_limit",
                    "failed total limit conversion", __FILE__, __LINE__);
  recordResourceFailure(failedStatus);
  Expect(!std::filesystem::exists(failedOutput), "failed conversion leaves no destination");

  // Defensive resource limits across export stages.
  ConversionLimits tinyInput = limits;
  tinyInput.maxInputBytes = 1024u;
  ConversionOutcome limitOutcome;
  const Status inputLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_input",
                                                                        false, tinyInput, limitOutcome, catalog);
  Check::CheckError(inputLimitStatus, ErrorCategory::ResourceExhausted, "conversion.input_limit",
                    "conversion input limit", __FILE__, __LINE__);
  recordResourceFailure(inputLimitStatus);
  ConversionLimits tinyPointers = limits;
  tinyPointers.maxPointerEntries = 1u;
  const Status pointerLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_pointer",
                                                                          false, tinyPointers, limitOutcome, catalog);
  Check::CheckError(pointerLimitStatus, ErrorCategory::ResourceExhausted, "conversion.limit_exceeded",
                    "conversion pointer limit", __FILE__, __LINE__);
  recordResourceFailure(pointerLimitStatus);
  ConversionLimits tinySource = limits;
  tinySource.maxGeneratedSourceBytes = 8u;
  const Status sourceLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_source",
                                                                         false, tinySource, limitOutcome, catalog);
  Check::CheckError(sourceLimitStatus, ErrorCategory::ResourceExhausted, "conversion.generated_source_limit",
                    "conversion source limit", __FILE__, __LINE__);
  recordResourceFailure(sourceLimitStatus);
  ConversionLimits tinyOutput = limits;
  tinyOutput.maxOutputFiles = 2u;
  const Status fileLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_files", false,
                                                                       tinyOutput, limitOutcome, catalog);
  Check::CheckError(fileLimitStatus, ErrorCategory::ResourceExhausted, "conversion.output_file_limit",
                    "conversion output file limit", __FILE__, __LINE__);
  recordResourceFailure(fileLimitStatus);
  ConversionLimits tinyBytes = limits;
  tinyBytes.maxOutputBytes = 100u;
  const Status bytesLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_bytes",
                                                                        false, tinyBytes, limitOutcome, catalog);
  Check::CheckError(bytesLimitStatus, ErrorCategory::ResourceExhausted, "conversion.output_bytes_limit",
                    "conversion output byte limit", __FILE__, __LINE__);
  recordResourceFailure(bytesLimitStatus);
  ConversionLimits tinyPackage = limits;
  tinyPackage.maxNativeDefinitionsPerPackage = 1u;
  const Status packageLimitStatus = CT::Conversion::ConvertROMToDirectory(imagePath, temporary.path / "limit_package",
                                                                          false, tinyPackage, limitOutcome, catalog);
  Check::CheckError(packageLimitStatus, ErrorCategory::ResourceExhausted, "conversion.native_package_limit",
                    "conversion package definition limit", __FILE__, __LINE__);
  recordResourceFailure(packageLimitStatus);

  // Direct extraction with tight per-record limits reports explicit resource limits.
  ConversionLimits tightText = limits;
  tightText.maxTextBytes = 2u;
  ROMReader reader;
  Check::CheckOk(ROMReader::Create(image.bytes, limits, reader), "resource reader", __FILE__, __LINE__);
  SemanticModel model;
  ConversionReport report;
  Check::CheckOk(CT::Conversion::ExtractSemantics(reader, tightText, model, report), "tight text extraction", __FILE__,
                 __LINE__);
  Expect(HasDiagnostic(report, "dialogue_texts", DiagnosticCategory::ResourceExhausted, "text_length_limit"),
         "tight text diagnostic");
  ConversionLimits tightScript = limits;
  tightScript.maxScriptInstructions = 1u;
  SemanticModel scriptModel;
  ConversionReport scriptReport;
  Check::CheckOk(CT::Conversion::ExtractSemantics(reader, tightScript, scriptModel, scriptReport),
                 "tight script extraction", __FILE__, __LINE__);
  Expect(scriptModel.scriptFunctions.empty(), "tight script instruction limit refuses function");
  Expect(HasDiagnostic(scriptReport, "field_event_entries", DiagnosticCategory::ResourceExhausted,
                       "script_instruction_limit"),
         "tight script diagnostic");
  RecordReference("resource-limit-refusals", resourceCodes);
  return failures;
}

int VerifyReferences()
{
  static const std::map<std::string, std::string> Expected = {
    {"identification-supported", "3933ba7f29414677b1360850a05b37a50086f30c135a7fcf612afab48e5936f4"},
    {"identification-unsupported", "454539f0ccd1930461a0e860628804755a9453da72439e89121b8dd1579a695f"},
    {"decompression-supported", "df0d77e861255cc4bf83cda8dd9d8bc305a3945c582200893988c494ef8037e0"},
    {"synthetic-conversion-summary", "9236c634b9e029f95bc7b220dd6fb10b3e177e93ecb02a9f4305d9c921a9b564"},
    {"synthetic-provenance", "b783a1eb0a03e1deb904251545b2489596ec853f847a511b0af041f2f00f3afe"},
    {"synthetic-diagnostics", "1937efaebf62df94cc46c7bdece9e61bcb0222f0d23d7853c6d0e2fc95181530"},
    {"synthetic-coverage", "e0807c457d4a70c060adac60c8b784c4b616c9a48cda5a384259450a8f29fcbe"},
    {"unknown-construct-diagnostics", "bafb4cb5939f86d7cf68143586818ca70eae3f7c33017e2a32231b9cb5ed967a"},
    {"unresolved-text-diagnostics", "96a596ec63ee33e39dc8c49f4e992a2ef1b5cf3ca5815a987c1eb37ef53688e7"},
    {"malformed-layout-diagnostics", "e280e80432e59abb1d0d670e919a8bfa6aec119dc340b607bf36fd1f1a4fa44b"},
    {"chest-alias-diagnostics", "f46d6bdd0770e763e922d3d51ed2d4af902461f2779c1a1cecbfc249013fb0c4"},
    {"roundtrip-revision", "e7c0438f1ceef6207be9499ebef84a208bf86a8c1b7b54f9f7666fd1e58287d3"},
    {"edited-content-summary", "9236c634b9e029f95bc7b220dd6fb10b3e177e93ecb02a9f4305d9c921a9b564"},
    {"runtime-original-output", "8c4da655e2848fe626e9ec477aa115dd33fc5daca3f1cf34bdbcd344099c2122"},
    {"runtime-edited-output", "0ac8bfe4ec95c61805a7693bebc0b7660517fe5105129e104d2cc04e49fe019e"},
    {"persistence-load-output", "787c5f7db3d44fd8f5514c10edeef9674cb4f3f8b01a8466263d84bc841273d2"},
    {"refusal-invalid-provenance-range", "365b649fa87741f22c144de901c3427f1dfad18c3a83a20ac482efda4476bd4c"},
    {"refusal-missing-provenance", "dd5d26a501f46f8d73c62a916d587740375ea7bea3cedac836e1839eba257d75"},
    {"refusal-generated-source-range", "bdc5719ecd4bd590da8ece5fde351d4175ff2201b56aec7fea83b948980bfd00"},
    {"refusal-missing-resolution-reference", "b368c2df008f550194cc6742368b1e4df5f6b89c686e324b5bc8f23f74d2c174"},
    {"refusal-duplicate-native-package", "4d8f53274becfe5729f144572f6866c14cc4aa3e7f4061533c635f6347eb1aaf"},
    {"refusal-malformed-metadata", "830660a179d241da7181ee0762c04a58a651629cb69945d757c1d07200915ece"},
    {"refusal-invalid-coverage", "e726f53e743f7065c2a1a1bfeb6afd9a36dece34ea77fe21ff75eeb579d3a4bd"},
    {"resource-limit-refusals", "a1fab11c9f4e89898c4c5274f97925d6644f9fbc58d312a20116d8e9d92ef0b5"},
  };
  const std::map<std::string, std::string>& actual = References();
  Expect(actual.size() == Expected.size(), "deterministic reference count");
  for (const auto& [label, digest] : Expected)
  {
    const auto iterator = actual.find(label);
    Expect(iterator != actual.end() && iterator->second == digest,
           std::string("deterministic reference mismatch: ") + label);
  }
  return failures;
}

} // namespace

int main()
{
  TestIdentification();
  TestDefensiveReadingAndDecompression();
  TestSyntheticConversion();
  TestUnknownConstructsAndMalformedFamilies();
  TestEditingRoundTripAndRuntime();
  TestProvenanceAndResolutionFailures();
  TestLayoutStructuralValidation();
  TestPublicationFaultInjection();
  TestPublicationAndLimits();
  VerifyReferences();
  if (failures != 0)
  {
    std::println(stderr, "m10-converter: {} checks failed", failures);
    return 1;
  }
  std::println("m10-converter: all checks passed");
  if (std::getenv("CT_M10_PRINT_REFERENCES") != nullptr)
    for (const auto& [label, digest] : References())
      std::println("m10-reference-final {} {}", label, digest);
  return 0;
}
