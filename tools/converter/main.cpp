#include "converter.hpp"
#include "rom.hpp"

#include <ct/core/status.hpp>

#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{

void PrintUsage(std::ostream& output)
{
  output << "usage:\n";
  output << "  gorgon-ritcher-converter identify --rom <path>\n";
  output << "  gorgon-ritcher-converter convert --rom <path> --out <directory> [--replace]\n";
  output << "  gorgon-ritcher-converter validate --content <directory>\n";
  output << "  gorgon-ritcher-converter provenance --content <directory> [--list]\n";
  output << "  gorgon-ritcher-converter coverage --content <directory>\n";
  output << "  gorgon-ritcher-converter diagnostics --content <directory>\n";
}

std::string HexByte(std::uint32_t value)
{
  std::ostringstream stream;
  stream << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << (value & 0xFFu);
  return stream.str();
}

std::string HexWord(std::uint32_t value)
{
  std::ostringstream stream;
  stream << "0x" << std::uppercase << std::hex << std::setw(4) << std::setfill('0') << (value & 0xFFFFu);
  return stream.str();
}

std::string HexCrc(std::uint32_t value)
{
  std::ostringstream stream;
  stream << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << value;
  return stream.str();
}

void PrintStatusError(const std::string& operation, const CT::Core::Status& status)
{
  for (const CT::Core::Diagnostic& diagnostic : status.Diagnostics())
    std::cerr << operation << ": " << diagnostic.code << ": " << diagnostic.message << "\n";
}

void PrintPublication(const CT::Conversion::ConverterPublicationResult& publication)
{
  std::cout << "publication disposition=" << CT::Conversion::ToString(publication.disposition)
            << " published=" << (publication.newArtifactPublished ? "1" : "0")
            << " previous_moved=" << (publication.previousMoved ? "1" : "0")
            << " previous_restored=" << (publication.previousRestored ? "1" : "0")
            << " previous_at_destination=" << (publication.previousAtDestination ? "1" : "0")
            << " previous_recoverable=" << (publication.previousRecoverable ? "1" : "0")
            << " cleanup_complete=" << (publication.cleanupComplete ? "1" : "0")
            << " staging_artifacts_remain=" << (publication.stagingArtifactsRemain ? "1" : "0")
            << " recovery_recommended=" << (publication.recoveryRecommended ? "1" : "0")
            << " retry_may_overwrite_recoverable=" << (publication.retryMayOverwriteRecoverable ? "1" : "0") << "\n";
  if (!publication.recoverableBackupPath.empty())
    std::cout << "recovery_path " << publication.recoverableBackupPath << "\n";
  if (!publication.stagingPath.empty())
    std::cout << "staging_path " << publication.stagingPath << "\n";
}

bool ParseSinglePath(const std::vector<std::string>& arguments, std::string_view option,
                     std::optional<std::string>& out)
{
  if (arguments.size() != 2u || arguments[0] != option)
    return false;
  out = arguments[1];
  return true;
}

int IdentifyCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> romPath;
  if (!ParseSinglePath(arguments, "--rom", romPath))
    return 2;
  CT::Conversion::RevisionIdentification identification;
  const CT::Core::Status status = CT::Conversion::IdentifyROMPath(*romPath, identification);
  if (!status)
  {
    PrintStatusError("identify", status);
    return 1;
  }
  std::cout << "status " << CT::Conversion::ToString(identification.status) << "\n";
  std::cout << "supported " << (identification.supported ? "true" : "false") << "\n";
  std::cout << "size " << identification.size << "\n";
  std::cout << "sha256 " << identification.sha256 << "\n";
  std::cout << "legacyDigest " << identification.legacyDigest << "\n";
  std::cout << "crc32 " << HexCrc(identification.checksum) << "\n";
  std::cout << "mapMode " << HexByte(identification.mapMode) << "\n";
  std::cout << "chipType " << HexByte(identification.chipType) << "\n";
  std::cout << "revision " << HexByte(identification.revision) << "\n";
  std::cout << "developer " << HexByte(identification.developer) << "\n";
  std::cout << "complement " << HexWord(identification.storedComplement) << "\n";
  std::cout << "checksum " << HexWord(identification.storedChecksum) << "\n";
  if (!identification.detail.empty())
    std::cout << "detail " << identification.detail << "\n";
  return identification.supported ? 0 : 3;
}

int ConvertCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> romPath;
  std::optional<std::string> outPath;
  bool replaceExisting = false;
  for (std::size_t index = 0; index < arguments.size(); ++index)
    if (arguments[index] == "--rom" && index + 1u < arguments.size() && !romPath.has_value())
      romPath = arguments[++index];
    else if (arguments[index] == "--out" && index + 1u < arguments.size() && !outPath.has_value())
      outPath = arguments[++index];
    else if (arguments[index] == "--replace" && !replaceExisting)
      replaceExisting = true;
    else
      return 2;
  if (!romPath.has_value() || !outPath.has_value())
    return 2;
  CT::Conversion::ConversionLimits limits;
  CT::Conversion::ConversionOutcome outcome;
  const CT::Core::Status status =
    CT::Conversion::ConvertROMToDirectory(*romPath, *outPath, replaceExisting, limits, outcome);
  const CT::Conversion::ConverterPublicationResult& publication = outcome.publication;
  std::cout << "converted " << (publication.newArtifactPublished ? "true" : "false") << "\n";
  PrintPublication(publication);
  if (publication.newArtifactPublished)
  {
    std::cout << "revision " << outcome.report.revisionSHA256 << "\n";
    std::cout << "converter " << outcome.report.converterVersion << "\n";
    std::cout << "files " << outcome.outputFiles.size() << "\n";
    for (const auto& [path, hash] : outcome.report.artifactHashes)
      std::cout << "artifact " << path << " " << hash << "\n";
    for (const CT::Conversion::CoverageRow& row : outcome.report.coverage)
      std::cout << "coverage " << row.family << " " << row.discovered << " " << row.examined << " " << row.supported
                << " " << row.converted << " " << row.refused << " " << row.unsupported << " " << row.unexamined << " "
                << row.nativeRecords << " " << row.provenanceCovered << " " << row.validated << " "
                << row.classification << "\n";
    std::cout << "diagnostics " << outcome.report.diagnostics.size() << "\n";
  }
  if (!status)
  {
    PrintStatusError("convert", status);
    if (!publication.recoverableBackupPath.empty())
      std::cerr << "convert: recoverable backup remains at " << publication.recoverableBackupPath << "\n";
    if (!publication.stagingPath.empty())
      std::cerr << "convert: staging artifacts remain at " << publication.stagingPath << "\n";
    if (publication.newArtifactPublished)
      return 3;
    if (publication.previousRestored)
      return 4;
    if (publication.previousMoved)
      return 5;
    return 1;
  }
  return 0;
}

int ValidateCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> contentPath;
  if (!ParseSinglePath(arguments, "--content", contentPath))
    return 2;
  CT::Conversion::ConversionLimits limits;
  CT::Conversion::ConversionOutcome outcome;
  const CT::Core::Status status = CT::Conversion::ValidateNativeContentRoot(*contentPath, limits, outcome);
  if (!status)
  {
    PrintStatusError("validate", status);
    return 1;
  }
  std::cout << "valid true\n";
  std::cout << "revision " << outcome.report.revisionSHA256 << "\n";
  std::cout << "converter " << outcome.report.converterVersion << "\n";
  std::cout << "nativeDefinitions " << outcome.nativeIDs.size() << "\n";
  std::cout << "provenanceRecords " << outcome.report.provenance.size() << "\n";
  std::cout << "coverageRows " << outcome.report.coverage.size() << "\n";
  std::cout << "diagnostics " << outcome.report.diagnostics.size() << "\n";
  std::cout << "authorModified " << (!outcome.modifiedArtifacts.empty() ? "true" : "false") << "\n";
  std::cout << "modifiedArtifacts " << outcome.modifiedArtifacts.size() << "\n";
  for (const CT::Conversion::ModifiedArtifact& modified : outcome.modifiedArtifacts)
    std::cout << "modified " << modified.path << " " << modified.originalSHA256 << " "
              << (modified.present ? modified.currentSHA256 : std::string("missing")) << "\n";
  return 0;
}

int ProvenanceCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> contentPath;
  bool listEntries = false;
  if (arguments.size() == 2u && arguments[0] == "--content")
    contentPath = arguments[1];
  else if (arguments.size() == 3u && arguments[0] == "--content" && arguments[2] == "--list")
  {
    contentPath = arguments[1];
    listEntries = true;
  }
  if (!contentPath.has_value())
    return 2;
  CT::Conversion::ConversionLimits limits;
  CT::Conversion::ConversionOutcome outcome;
  const CT::Core::Status status = CT::Conversion::ValidateNativeContentRoot(*contentPath, limits, outcome);
  if (!status)
  {
    PrintStatusError("provenance", status);
    return 1;
  }
  std::size_t sourceCount = 0;
  std::size_t derivedCount = 0;
  std::size_t generatedCount = 0;
  for (const CT::Conversion::ProvenanceEntry& entry : outcome.report.provenance)
    if (entry.origin == "source")
      ++sourceCount;
    else if (entry.origin == "derived")
      ++derivedCount;
    else if (entry.origin == "generated")
      ++generatedCount;
  std::cout << "valid true\n";
  std::cout << "revision " << outcome.report.revisionSHA256 << "\n";
  std::cout << "converter " << outcome.report.converterVersion << "\n";
  std::cout << "records " << outcome.report.provenance.size() << "\n";
  std::cout << "nativeIdentities " << outcome.nativeIDs.size() << "\n";
  std::cout << "sourceOrigins " << sourceCount << "\n";
  std::cout << "derivedOrigins " << derivedCount << "\n";
  std::cout << "generatedOrigins " << generatedCount << "\n";
  if (listEntries)
    for (const CT::Conversion::ProvenanceEntry& entry : outcome.report.provenance)
      std::cout << "record " << entry.nativeID << " " << entry.origin << " " << entry.transformation << " "
                << entry.component << " " << entry.evidence << " " << entry.source.family << " " << entry.source.record
                << " " << (entry.source.hasRange ? "range" : "no_range") << " " << entry.source.offset << " "
                << entry.source.size << " " << (entry.limitation.empty() ? "none" : entry.limitation) << "\n";
  return 0;
}

int CoverageCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> contentPath;
  if (!ParseSinglePath(arguments, "--content", contentPath))
    return 2;
  CT::Conversion::ConversionLimits limits;
  CT::Conversion::ConversionOutcome outcome;
  const CT::Core::Status status = CT::Conversion::ValidateNativeContentRoot(*contentPath, limits, outcome);
  if (!status)
  {
    PrintStatusError("coverage", status);
    return 1;
  }
  std::cout << "family discovered examined supported converted refused unsupported unexamined native provenance "
               "validated classification limitations\n";
  for (const CT::Conversion::CoverageRow& row : outcome.report.coverage)
    std::cout << row.family << " " << row.discovered << " " << row.examined << " " << row.supported << " "
              << row.converted << " " << row.refused << " " << row.unsupported << " " << row.unexamined << " "
              << row.nativeRecords << " " << row.provenanceCovered << " " << row.validated << " " << row.classification
              << " " << row.limitations << "\n";
  return 0;
}

int DiagnosticsCommand(const std::vector<std::string>& arguments)
{
  std::optional<std::string> contentPath;
  if (!ParseSinglePath(arguments, "--content", contentPath))
    return 2;
  CT::Conversion::ConversionLimits limits;
  CT::Conversion::ConversionOutcome outcome;
  const CT::Core::Status status = CT::Conversion::ValidateNativeContentRoot(*contentPath, limits, outcome);
  if (!status)
  {
    PrintStatusError("diagnostics", status);
    return 1;
  }
  std::cout << "diagnostics " << outcome.report.diagnostics.size() << "\n";
  for (const CT::Conversion::DiagnosticEntry& entry : outcome.report.diagnostics)
    std::cout << "diagnostic " << entry.family << " " << entry.record << " " << (entry.hasRange ? "range" : "no_range")
              << " " << entry.offset << " " << entry.size << " " << CT::Conversion::ToString(entry.category) << " "
              << entry.stage << " " << (entry.nativeID.empty() ? "none" : entry.nativeID) << " "
              << (entry.refused ? "true" : "false") << " " << entry.detail << " "
              << (entry.limitation.empty() ? "none" : entry.limitation) << "\n";
  return 0;
}

} // namespace

int main(int argc, char** argv)
{
  if (argc < 2)
  {
    PrintUsage(std::cerr);
    return 2;
  }
  const std::string command = argv[1];
  if (command == "--help" || command == "-h")
  {
    PrintUsage(std::cout);
    return 0;
  }
  std::vector<std::string> arguments;
  for (int index = 2; index < argc; ++index)
    arguments.emplace_back(argv[index]);
  int result = 2;
  if (command == "identify")
    result = IdentifyCommand(arguments);
  else if (command == "convert")
    result = ConvertCommand(arguments);
  else if (command == "validate")
    result = ValidateCommand(arguments);
  else if (command == "provenance")
    result = ProvenanceCommand(arguments);
  else if (command == "coverage")
    result = CoverageCommand(arguments);
  else if (command == "diagnostics")
    result = DiagnosticsCommand(arguments);
  if (result == 2)
    PrintUsage(std::cerr);
  return result;
}
