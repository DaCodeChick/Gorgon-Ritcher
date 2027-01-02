#include "provenance.hpp"
#include "test_m10_support.hpp"

#include <ct/core/status.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <print>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{

using CT::Conversion::ConversionLimits;
using CT::Conversion::ConversionOutcome;
using CT::Conversion::ConversionReport;
using CT::Conversion::ROMReader;
using CT::Conversion::ROMRevisionSpec;
using CT::Conversion::SemanticModel;
using CT::Core::ErrorCategory;
using CT::Core::Status;

std::uint64_t NowMicros()
{
  return static_cast<std::uint64_t>(
    std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::map<std::string, std::string> ReadTree(const std::filesystem::path& root)
{
  std::map<std::string, std::string> files;
  for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(root))
    if (entry.is_regular_file())
    {
      std::ifstream input(entry.path(), std::ios::binary);
      std::string content;
      input.seekg(0, std::ios::end);
      const std::streamoff length = input.tellg();
      input.seekg(0, std::ios::beg);
      if (length > 0)
      {
        content.resize(static_cast<std::size_t>(length));
        input.read(content.data(), length);
      }
      files[std::filesystem::relative(entry.path(), root).generic_string()] = std::move(content);
    }
  return files;
}

void PrintUsage(std::FILE* out)
{
  std::println(out, "Usage: gorgon-ritcher-m10-budget [--rom PATH]");
}

std::uint64_t PeakResidentValue()
{
  rusage usage{};
  if (getrusage(RUSAGE_SELF, &usage) != 0)
    return 0;
  return static_cast<std::uint64_t>(usage.ru_maxrss);
}

} // namespace

int main(int argc, char** argv)
{
  std::string romPath;
  for (int index = 1; index < argc; ++index)
  {
    const std::string argument = argv[index];
    if (argument == "--help" || argument == "-h")
    {
      PrintUsage(stdout);
      return 0;
    }
    if (argument == "--rom" && index + 1 < argc)
    {
      romPath = argv[++index];
      continue;
    }
    std::println(stderr, "gorgon-ritcher-m10-budget: unknown or incomplete argument");
    PrintUsage(stderr);
    return 2;
  }

  const std::filesystem::path temporaryRoot =
    std::filesystem::temp_directory_path() / ("ct_m10_budget_" + std::to_string(static_cast<long long>(::getpid())));
  std::error_code cleanupError;
  std::filesystem::remove_all(temporaryRoot, cleanupError);
  std::filesystem::create_directories(temporaryRoot, cleanupError);
  if (cleanupError)
  {
    std::println(stderr, "gorgon-ritcher-m10-budget: cannot create temporary directory");
    return 1;
  }

  const auto runSynthetic = [&]()
  {
    const std::uint64_t buildStart = NowMicros();
    const CT::ConversionTest::SyntheticImage image = CT::ConversionTest::MakeSyntheticImage();
    const std::uint64_t buildElapsed = NowMicros() - buildStart;
    const ROMRevisionSpec spec = CT::ConversionTest::MakeSyntheticSpec(image);
    const std::span<const ROMRevisionSpec> catalog(&spec, 1u);
    ConversionLimits limits;

    const std::uint64_t identifyStart = NowMicros();
    const CT::Conversion::RevisionIdentification identification =
      CT::Conversion::IdentifyROMBytes(image.bytes, catalog);
    const std::uint64_t identifyElapsed = NowMicros() - identifyStart;
    std::println("m10-budget synthetic-fixture bytes={} micros={}", image.bytes.size(), buildElapsed);
    std::println("m10-budget synthetic-identification supported={} micros={}", identification.supported ? 1 : 0,
                 identifyElapsed);

    ROMReader reader;
    const std::uint64_t readerStart = NowMicros();
    const Status readerStatus = ROMReader::Create(image.bytes, limits, reader);
    const std::uint64_t readerElapsed = NowMicros() - readerStart;
    std::println("m10-budget bounded-reader ok={} bytes={} micros={}", readerStatus ? 1 : 0, image.bytes.size(),
                 readerElapsed);

    std::vector<std::uint8_t> decoded;
    std::size_t consumed = 0;
    const std::uint64_t decompressStart = NowMicros();
    const Status decompressStatus = CT::Conversion::DecompressAt(reader, 0xF00000u, limits, decoded, consumed);
    const std::uint64_t decompressElapsed = NowMicros() - decompressStart;
    std::println("m10-budget decompression ok={} decoded={} consumed={} micros={}", decompressStatus ? 1 : 0,
                 decoded.size(), consumed, decompressElapsed);

    SemanticModel model;
    ConversionReport report;
    report.revisionSHA256 = identification.sha256;
    report.converterVersion = std::string(CT::Conversion::ConverterVersion);
    const std::uint64_t extractStart = NowMicros();
    const Status extractStatus = CT::Conversion::ExtractSemantics(reader, limits, model, report);
    const std::uint64_t extractElapsed = NowMicros() - extractStart;
    std::println(
      "m10-budget extraction ok={} places={} layouts={} texts={} scripts={} enemies={} songs={} effects={} "
      "palettes={} diagnostics={} micros={}",
      extractStatus ? 1 : 0, model.places.size(), model.layouts.size(), model.texts.size(),
      model.scriptFunctions.size(), model.enemies.size(), model.songs.size(), model.effects.size(),
      model.palettes.size(), report.diagnostics.size(), extractElapsed);

    std::map<std::string, std::string> files;
    const std::uint64_t emitStart = NowMicros();
    const Status emitStatus = CT::Conversion::EmitNativeContent(model, limits, report, files);
    const std::uint64_t emitElapsed = NowMicros() - emitStart;
    std::size_t emittedBytes = 0;
    for (const auto& [path, content] : files)
    {
      static_cast<void>(path);
      emittedBytes += content.size();
    }
    std::println("m10-budget emission ok={} files={} bytes={} provenance={} micros={}", emitStatus ? 1 : 0,
                 files.size(), emittedBytes, report.provenance.size(), emitElapsed);

    std::string provenanceText;
    std::string coverageText;
    std::string diagnosticsText;
    const std::uint64_t metadataStart = NowMicros();
    const Status serializeStatus = CT::Conversion::SerializeProvenance(report, provenanceText);
    const Status coverageSerializeStatus = CT::Conversion::SerializeCoverage(report, coverageText);
    const Status diagnosticsSerializeStatus = CT::Conversion::SerializeDiagnostics(report, diagnosticsText);
    ConversionReport parsed;
    const Status provenanceParseStatus = CT::Conversion::ParseProvenance(provenanceText, limits, parsed);
    const Status coverageParseStatus = CT::Conversion::ParseCoverage(coverageText, limits, parsed);
    const Status diagnosticsParseStatus = CT::Conversion::ParseDiagnostics(diagnosticsText, limits, parsed);
    std::set<std::string> provenanceIDs;
    for (const CT::Conversion::ProvenanceEntry& entry : parsed.provenance)
      provenanceIDs.insert(entry.nativeID);
    const Status provenanceValidateStatus = CT::Conversion::ValidateProvenanceCoverage(parsed, provenanceIDs, limits);
    const std::uint64_t metadataElapsed = NowMicros() - metadataStart;
    const bool metadataOk = serializeStatus && coverageSerializeStatus && diagnosticsSerializeStatus &&
                            provenanceParseStatus && coverageParseStatus && diagnosticsParseStatus &&
                            provenanceValidateStatus;
    std::println(
      "m10-budget provenance-validation ok={} provenance_bytes={} coverage_bytes={} diagnostics_bytes={} "
      "micros={}",
      metadataOk ? 1 : 0, provenanceText.size(), coverageText.size(), diagnosticsText.size(), metadataElapsed);

    const std::filesystem::path syntheticImagePath = temporaryRoot / "input" / "synthetic.bin";
    std::filesystem::create_directories(syntheticImagePath.parent_path());
    CT::ConversionTest::WriteFile(syntheticImagePath, image.bytes);
    const std::filesystem::path firstRoot = temporaryRoot / "first";
    const std::filesystem::path secondRoot = temporaryRoot / "second";
    ConversionOutcome firstOutcome;
    ConversionOutcome secondOutcome;
    const std::uint64_t convertStart = NowMicros();
    const Status firstConvert =
      CT::Conversion::ConvertROMToDirectory(syntheticImagePath, firstRoot, false, limits, firstOutcome, catalog);
    const std::uint64_t firstConvertElapsed = NowMicros() - convertStart;
    const std::uint64_t convertSecondStart = NowMicros();
    const Status secondConvert =
      CT::Conversion::ConvertROMToDirectory(syntheticImagePath, secondRoot, false, limits, secondOutcome, catalog);
    const std::uint64_t secondConvertElapsed = NowMicros() - convertSecondStart;
    const std::map<std::string, std::string> firstTree = ReadTree(firstRoot);
    const std::map<std::string, std::string> secondTree = ReadTree(secondRoot);
    const bool deterministic = firstTree == secondTree;
    std::size_t outputBytes = 0;
    for (const auto& [path, content] : firstTree)
    {
      static_cast<void>(path);
      outputBytes += content.size();
    }
    std::println(
      "m10-budget synthetic-conversion ok={} deterministic={} files={} bytes={} first_micros={} "
      "second_micros={} identities={}",
      (firstConvert && secondConvert) ? 1 : 0, deterministic ? 1 : 0, firstTree.size(), outputBytes,
      firstConvertElapsed, secondConvertElapsed, firstOutcome.nativeIDs.size());

    // Malformed stream rejection calibration.
    std::vector<std::uint8_t> malformed = image.bytes;
    malformed[0x300000u] = 0xFFu;
    malformed[0x300001u] = 0xFFu;
    ROMReader malformedReader;
    const Status malformedReaderStatus = ROMReader::Create(malformed, limits, malformedReader);
    const std::uint64_t rejectionStart = NowMicros();
    std::uint32_t rejectedCount = 0;
    for (std::uint32_t iteration = 0; iteration < 100u; ++iteration)
    {
      std::vector<std::uint8_t> rejected;
      std::size_t rejectedConsumed = 0;
      if (!CT::Conversion::DecompressAt(malformedReader, 0xF00000u, limits, rejected, rejectedConsumed))
        ++rejectedCount;
    }
    const std::uint64_t rejectionElapsed = NowMicros() - rejectionStart;
    std::println("m10-budget malformed-rejection ok={} rejected={} iterations=100 micros={}",
                 (malformedReaderStatus && rejectedCount == 100u) ? 1 : 0, rejectedCount, rejectionElapsed);

    // Tight limit rejection calibration.
    ConversionLimits tight = limits;
    tight.maxOutputBytes = 100u;
    ConversionOutcome tightOutcome;
    const std::uint64_t tightStart = NowMicros();
    const Status tightStatus = CT::Conversion::ConvertROMToDirectory(syntheticImagePath, temporaryRoot / "tight", false,
                                                                     tight, tightOutcome, catalog);
    const std::uint64_t tightElapsed = NowMicros() - tightStart;
    const bool tightRejected = !tightStatus && !tightStatus.Diagnostics().empty() &&
                               tightStatus.Diagnostics().front().category == ErrorCategory::ResourceExhausted;
    std::println("m10-budget limit-rejection ok={} micros={} code={}", tightRejected ? 1 : 0, tightElapsed,
                 tightStatus.Diagnostics().empty() ? "none" : tightStatus.Diagnostics().front().code);
    const bool allOk = firstConvert && secondConvert && deterministic && metadataOk && readerStatus &&
                       decompressStatus && extractStatus && emitStatus && firstOutcome.nativeIDs.size() > 0u;
    return allOk ? 0 : 1;
  };

  const bool syntheticOk = runSynthetic() == 0;

  if (!romPath.empty())
  {
    const std::uint64_t identifyStart = NowMicros();
    CT::Conversion::RevisionIdentification identification;
    const Status identifyStatus = CT::Conversion::IdentifyROMPath(romPath, identification);
    const std::uint64_t identifyElapsed = NowMicros() - identifyStart;
    std::println("m10-budget actual-identification ok={} size={} micros={}",
                 (identifyStatus && identification.supported) ? 1 : 0, identification.size, identifyElapsed);
    CT::Conversion::ConversionOutcome identificationOutcome;
    const Status convertStatus = CT::Conversion::ConvertROMToDirectory(romPath, temporaryRoot / "actual", false,
                                                                       ConversionLimits{}, identificationOutcome);
    const auto& coverage = identificationOutcome.report.coverage;
    std::uint64_t convertedRecords = 0;
    std::uint64_t discoveredRecords = 0;
    for (const CT::Conversion::CoverageRow& row : coverage)
    {
      convertedRecords += row.converted;
      discoveredRecords += row.discovered;
    }
    const std::map<std::string, std::string> actualTree = ReadTree(temporaryRoot / "actual");
    std::uint64_t actualBytes = 0;
    for (const auto& [path, content] : actualTree)
    {
      static_cast<void>(path);
      actualBytes += content.size();
    }
    std::println(
      "m10-budget actual-conversion ok={} files={} bytes={} native_definitions={} provenance_records={} "
      "diagnostics={} coverage_rows={} discovered_records={} converted_records={}",
      (identifyStatus && convertStatus) ? 1 : 0, actualTree.size(), actualBytes, identificationOutcome.nativeIDs.size(),
      identificationOutcome.report.provenance.size(), identificationOutcome.report.diagnostics.size(), coverage.size(),
      discoveredRecords, convertedRecords);
    const Status validateStatus =
      CT::Conversion::ValidateNativeContentRoot(temporaryRoot / "actual", ConversionLimits{}, identificationOutcome);
    std::println("m10-budget actual-validation ok={}", validateStatus ? 1 : 0);
  }

  std::println("m10-budget observed-maxrss-value={} note=platform_getrusage_ru_maxrss", PeakResidentValue());
  std::println(
    "m10-budget configured-limits input={} compressed_input={} decompressed={} pointer_entries={} "
    "family_records={} text_bytes={} script_instructions={} provenance={} diagnostics={} output_files={} "
    "output_bytes={} generated_source_bytes={}",
    ConversionLimits{}.maxInputBytes, ConversionLimits{}.maxCompressedInputBytes,
    ConversionLimits{}.maxDecompressedBytes, ConversionLimits{}.maxPointerEntries, ConversionLimits{}.maxFamilyRecords,
    ConversionLimits{}.maxTextBytes, ConversionLimits{}.maxScriptInstructions, ConversionLimits{}.maxProvenanceRecords,
    ConversionLimits{}.maxDiagnostics, ConversionLimits{}.maxOutputFiles, ConversionLimits{}.maxOutputBytes,
    ConversionLimits{}.maxGeneratedSourceBytes);

  std::filesystem::remove_all(temporaryRoot, cleanupError);
  if (!syntheticOk || cleanupError)
  {
    std::println(stderr, "gorgon-ritcher-m10-budget: measurement failed");
    return 1;
  }
  std::println("m10-budget: all measurements completed");
  return 0;
}
