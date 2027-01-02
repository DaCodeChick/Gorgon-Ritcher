#include "converter.hpp"
#include "rom.hpp"

#include <ct/core/status.hpp>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <vector>

namespace
{

void PrintUsage(std::FILE* output)
{
  std::println(output,
               "usage:\n"
               "  gorgon-ritcher-converter identify --rom <path>\n"
               "  gorgon-ritcher-converter convert --rom <path> --out <directory> [--replace]\n"
               "  gorgon-ritcher-converter validate --content <directory>\n"
               "  gorgon-ritcher-converter provenance --content <directory> [--list]\n"
               "  gorgon-ritcher-converter coverage --content <directory>\n"
               "  gorgon-ritcher-converter diagnostics --content <directory>");
}

std::string HexByte(std::uint32_t value)
{
  return std::format("0x{:02X}", value & 0xFFu);
}

std::string HexWord(std::uint32_t value)
{
  return std::format("0x{:04X}", value & 0xFFFFu);
}

std::string HexCrc(std::uint32_t value)
{
  return std::format("{:08X}", value);
}

void PrintStatusError(std::string_view operation, const CT::Core::Status& status)
{
  for (const CT::Core::Diagnostic& diagnostic : status.Diagnostics())
    std::println(stderr, "{}: {}: {}", operation, diagnostic.code, diagnostic.message);
}

void PrintPublication(const CT::Conversion::ConverterPublicationResult& publication)
{
  std::println(
    "publication disposition={} published={} previous_moved={} previous_restored={} "
    "previous_at_destination={} previous_recoverable={} cleanup_complete={} staging_artifacts_remain={} "
    "recovery_recommended={} retry_may_overwrite_recoverable={}",
    CT::Conversion::ToString(publication.disposition), publication.newArtifactPublished ? 1 : 0,
    publication.previousMoved ? 1 : 0, publication.previousRestored ? 1 : 0, publication.previousAtDestination ? 1 : 0,
    publication.previousRecoverable ? 1 : 0, publication.cleanupComplete ? 1 : 0,
    publication.stagingArtifactsRemain ? 1 : 0, publication.recoveryRecommended ? 1 : 0,
    publication.retryMayOverwriteRecoverable ? 1 : 0);
  if (!publication.recoverableBackupPath.empty())
    std::println("recovery_path {}", publication.recoverableBackupPath);
  if (!publication.stagingPath.empty())
    std::println("staging_path {}", publication.stagingPath);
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
  std::println("status {}", CT::Conversion::ToString(identification.status));
  std::println("supported {}", identification.supported ? "true" : "false");
  std::println("size {}", identification.size);
  std::println("sha256 {}", identification.sha256);
  std::println("legacyDigest {}", identification.legacyDigest);
  std::println("crc32 {}", HexCrc(identification.checksum));
  std::println("mapMode {}", HexByte(identification.mapMode));
  std::println("chipType {}", HexByte(identification.chipType));
  std::println("revision {}", HexByte(identification.revision));
  std::println("developer {}", HexByte(identification.developer));
  std::println("complement {}", HexWord(identification.storedComplement));
  std::println("checksum {}", HexWord(identification.storedChecksum));
  if (!identification.detail.empty())
    std::println("detail {}", identification.detail);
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
  std::println("converted {}", publication.newArtifactPublished ? "true" : "false");
  PrintPublication(publication);
  if (publication.newArtifactPublished)
  {
    std::println("revision {}", outcome.report.revisionSHA256);
    std::println("converter {}", outcome.report.converterVersion);
    std::println("files {}", outcome.outputFiles.size());
    for (const auto& [path, hash] : outcome.report.artifactHashes)
      std::println("artifact {} {}", path, hash);
    for (const CT::Conversion::CoverageRow& row : outcome.report.coverage)
      std::println("coverage {} {} {} {} {} {} {} {} {} {} {} {}", row.family, row.discovered, row.examined,
                   row.supported, row.converted, row.refused, row.unsupported, row.unexamined, row.nativeRecords,
                   row.provenanceCovered, row.validated, row.classification);
    std::println("diagnostics {}", outcome.report.diagnostics.size());
  }
  if (!status)
  {
    PrintStatusError("convert", status);
    if (!publication.recoverableBackupPath.empty())
      std::println(stderr, "convert: recoverable backup remains at {}", publication.recoverableBackupPath);
    if (!publication.stagingPath.empty())
      std::println(stderr, "convert: staging artifacts remain at {}", publication.stagingPath);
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
  std::println("valid true");
  std::println("revision {}", outcome.report.revisionSHA256);
  std::println("converter {}", outcome.report.converterVersion);
  std::println("nativeDefinitions {}", outcome.nativeIDs.size());
  std::println("provenanceRecords {}", outcome.report.provenance.size());
  std::println("coverageRows {}", outcome.report.coverage.size());
  std::println("diagnostics {}", outcome.report.diagnostics.size());
  std::println("authorModified {}", !outcome.modifiedArtifacts.empty() ? "true" : "false");
  std::println("modifiedArtifacts {}", outcome.modifiedArtifacts.size());
  for (const CT::Conversion::ModifiedArtifact& modified : outcome.modifiedArtifacts)
    std::println("modified {} {} {}", modified.path, modified.originalSHA256,
                 modified.present ? modified.currentSHA256 : std::string("missing"));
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
  std::println("valid true");
  std::println("revision {}", outcome.report.revisionSHA256);
  std::println("converter {}", outcome.report.converterVersion);
  std::println("records {}", outcome.report.provenance.size());
  std::println("nativeIdentities {}", outcome.nativeIDs.size());
  std::println("sourceOrigins {}", sourceCount);
  std::println("derivedOrigins {}", derivedCount);
  std::println("generatedOrigins {}", generatedCount);
  if (listEntries)
    for (const CT::Conversion::ProvenanceEntry& entry : outcome.report.provenance)
      std::println("record {} {} {} {} {} {} {} {} {} {} {}", entry.nativeID, entry.origin, entry.transformation,
                   entry.component, entry.evidence, entry.source.family, entry.source.record,
                   entry.source.hasRange ? "range" : "no_range", entry.source.offset, entry.source.size,
                   entry.limitation.empty() ? "none" : entry.limitation);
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
  std::println(
    "family discovered examined supported converted refused unsupported unexamined native provenance "
    "validated classification limitations");
  for (const CT::Conversion::CoverageRow& row : outcome.report.coverage)
    std::println("{} {} {} {} {} {} {} {} {} {} {} {} {}", row.family, row.discovered, row.examined, row.supported,
                 row.converted, row.refused, row.unsupported, row.unexamined, row.nativeRecords, row.provenanceCovered,
                 row.validated, row.classification, row.limitations);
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
  std::println("diagnostics {}", outcome.report.diagnostics.size());
  for (const CT::Conversion::DiagnosticEntry& entry : outcome.report.diagnostics)
    std::println("diagnostic {} {} {} {} {} {} {} {} {} {} {}", entry.family, entry.record,
                 entry.hasRange ? "range" : "no_range", entry.offset, entry.size,
                 CT::Conversion::ToString(entry.category), entry.stage,
                 entry.nativeID.empty() ? "none" : entry.nativeID, entry.refused ? "true" : "false", entry.detail,
                 entry.limitation.empty() ? "none" : entry.limitation);
  return 0;
}

} // namespace

int main(int argc, char** argv)
{
  if (argc < 2)
  {
    PrintUsage(stderr);
    return 2;
  }
  const std::string command = argv[1];
  if (command == "--help" || command == "-h")
  {
    PrintUsage(stdout);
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
    PrintUsage(stderr);
  return result;
}
