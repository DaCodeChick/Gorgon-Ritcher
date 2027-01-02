#include "converter.hpp"
#include "converter_internal.hpp"
#include "provenance.hpp"

#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content_io/authored_content.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace CT::Conversion
{
namespace
{

constexpr std::size_t MaxMetadataFileBytes = 8u * 1024u * 1024u;
constexpr std::string_view StagingPrefix = ".ctconvert-stage-";
constexpr std::string_view BackupPrefix = ".ctconvert-backup-";

struct ParsedSummary final
{
  std::string revision{};
  std::string converter{};
  std::vector<std::pair<std::string, std::string>> artifacts{};
};

std::filesystem::path NormalizePath(const std::filesystem::path& path)
{
  std::error_code error;
  std::filesystem::path absolute = std::filesystem::absolute(path, error);
  if (error)
    absolute = path;
  std::filesystem::path canonical = std::filesystem::weakly_canonical(absolute, error);
  if (!error)
    return canonical.lexically_normal();
  return absolute.lexically_normal();
}

bool IsWithin(const std::filesystem::path& child, const std::filesystem::path& parent)
{
  const std::filesystem::path relative = child.lexically_relative(parent);
  if (relative.empty())
    return false;
  if (relative == std::filesystem::path("."))
    return true;
  const std::filesystem::path first = *relative.begin();
  return first != std::filesystem::path("..");
}

bool IsExistingDirectory(const std::filesystem::path& path) noexcept
{
  std::error_code error;
  const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
  return !error && std::filesystem::exists(status) && !std::filesystem::is_symlink(status) &&
         std::filesystem::is_directory(status);
}

Core::Status ReadBoundedRegularFile(const std::filesystem::path& path, std::size_t maxBytes, std::string& out)
{
  std::error_code error;
  const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
  if (error || !std::filesystem::exists(status))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_missing",
                "conversion metadata file is missing");
  if (std::filesystem::is_symlink(status) || !std::filesystem::is_regular_file(status))
    return Fail(Core::ErrorCategory::Validation, "conversion.metadata_invalid",
                "conversion metadata path is not a regular file");
  const std::uintmax_t size = std::filesystem::file_size(path, error);
  if (error || size > maxBytes)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.metadata_limit",
                "conversion metadata file exceeds the configured byte limit");
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_io", "cannot open conversion metadata file");
  std::string data(static_cast<std::size_t>(size), '\0');
  input.read(data.data(), static_cast<std::streamsize>(data.size()));
  if (!input || input.gcount() != static_cast<std::streamsize>(data.size()))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.metadata_io", "cannot read conversion metadata file");
  out = std::move(data);
  return Core::Status::Ok();
}

Core::Status WriteStagedFile(const std::filesystem::path& stageRoot, std::string_view relativePath,
                             std::string_view content)
{
  const std::filesystem::path target = stageRoot / std::filesystem::path(relativePath);
  std::error_code error;
  std::filesystem::create_directories(target.parent_path(), error);
  if (error)
    return Fail(Core::ErrorCategory::Refused, "conversion.stage_write_failed", "cannot create staged output directory");
  std::ofstream output(target, std::ios::binary | std::ios::trunc);
  if (!output)
    return Fail(Core::ErrorCategory::Refused, "conversion.stage_write_failed", "cannot open staged output file");
  output.write(content.data(), static_cast<std::streamsize>(content.size()));
  output.flush();
  if (!output.good())
    return Fail(Core::ErrorCategory::Refused, "conversion.stage_write_failed", "cannot write staged output file");
  output.close();
  if (!output.good())
    return Fail(Core::ErrorCategory::Refused, "conversion.stage_write_failed", "cannot close staged output file");
  return Core::Status::Ok();
}

bool RemoveDirectory(const std::filesystem::path& path) noexcept
{
  std::error_code error;
  const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
  if (error || !std::filesystem::exists(status))
    return true;
  error.clear();
  std::filesystem::remove_all(path, error);
  if (error)
    return false;
  const std::filesystem::file_status remaining = std::filesystem::symlink_status(path, error);
  return error || !std::filesystem::exists(remaining);
}

std::string DestinationToken(const std::filesystem::path& destination)
{
  const std::string name = destination.filename().string();
  const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(name.data()), name.size());
  return CalculateSHA256(bytes).substr(0u, 16u);
}

bool FindRecoverableBackup(const std::filesystem::path& parent, const std::string& token, std::filesystem::path& out)
{
  std::vector<std::filesystem::path> matches;
  std::error_code error;
  if (!std::filesystem::exists(parent, error))
    return false;
  const std::string suffix = "-" + token;
  for (std::filesystem::directory_iterator iterator(parent, error), end; !error && iterator != end;
       iterator.increment(error))
  {
    const std::string name = iterator->path().filename().string();
    if (name.rfind(std::string(BackupPrefix), 0u) != 0u)
      continue;
    if (name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
      matches.push_back(iterator->path());
  }
  std::sort(matches.begin(), matches.end());
  if (matches.empty())
    return false;
  out = matches.front();
  return true;
}

Core::Status PrepareDestination(const std::filesystem::path& romPath, const std::filesystem::path& outRoot,
                                bool replaceExisting, std::filesystem::path& normalizedDestination)
{
  if (outRoot.empty())
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_destination", "output path is empty");
  {
    std::error_code lexicalError;
    const std::filesystem::path lexicalDestination =
      std::filesystem::absolute(outRoot, lexicalError).lexically_normal();
    if (!lexicalError)
    {
      const std::filesystem::file_status lexicalStatus =
        std::filesystem::symlink_status(lexicalDestination, lexicalError);
      if (!lexicalError && std::filesystem::is_symlink(lexicalStatus))
        return Fail(Core::ErrorCategory::Validation, "conversion.invalid_destination",
                    "existing output path is not a non-symlink directory");
    }
  }
  normalizedDestination = NormalizePath(outRoot);
  if (normalizedDestination == normalizedDestination.root_path() || normalizedDestination.filename().empty() ||
      normalizedDestination.filename() == "." || normalizedDestination.filename() == "..")
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_destination",
                "output path must name a dedicated directory");
  const std::filesystem::path romAbsolute = NormalizePath(romPath);
  const std::filesystem::path romDirectory = romAbsolute.parent_path();
  if (IsWithin(normalizedDestination, romDirectory) || IsWithin(romAbsolute, normalizedDestination))
    return Fail(Core::ErrorCategory::Refused, "conversion.destination_contains_input",
                "output directory must be outside the source image directory");
  std::filesystem::path probe = normalizedDestination;
  std::error_code error;
  if (!std::filesystem::exists(probe, error))
    probe = probe.parent_path();
  while (!probe.empty())
  {
    if (std::filesystem::exists(probe / ".git", error))
      return Fail(Core::ErrorCategory::Refused, "conversion.destination_in_repository",
                  "output directory must not be inside a repository worktree");
    const std::filesystem::path parent = probe.parent_path();
    if (parent == probe)
      break;
    probe = parent;
  }
  const std::filesystem::file_status status = std::filesystem::symlink_status(normalizedDestination, error);
  if (!error && status.type() != std::filesystem::file_type::not_found &&
      status.type() != std::filesystem::file_type::none)
  {
    if (std::filesystem::is_symlink(status) || !std::filesystem::is_directory(status))
      return Fail(Core::ErrorCategory::Validation, "conversion.invalid_destination",
                  "existing output path is not a non-symlink directory");
    if (!replaceExisting)
      return Fail(Core::ErrorCategory::Refused, "conversion.output_exists",
                  "output directory already exists and replacement was not authorized");
  }
  else if (error && error != std::errc::no_such_file_or_directory)
  {
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_destination",
                "output directory status cannot be determined");
  }
  return Core::Status::Ok();
}

std::string SummaryText(const ConversionReport& report)
{
  std::string text;
  text += "ct-conversion-summary-v1\n";
  text += "revision=\"" + report.revisionSHA256 + "\"\n";
  text += "converter=\"" + report.converterVersion + "\"\n";
  for (const auto& [path, hash] : report.artifactHashes)
    text += "artifact \"" + path + "\" \"" + hash + "\"\n";
  return text;
}

bool ParseQuotedToken(std::string_view text, std::size_t& at, std::string& out)
{
  if (at >= text.size() || text[at] != '"')
    return false;
  ++at;
  const std::size_t close = text.find('"', at);
  if (close == std::string_view::npos)
    return false;
  const std::string_view value = text.substr(at, close - at);
  for (const char character : value)
    if (character == '\\' || character == '"' || character == '\n' || character == '\r' || character == '\0')
      return false;
  out.assign(value);
  at = close + 1u;
  return true;
}

bool ParseSummaryField(std::string_view line, std::string_view key, std::string& out)
{
  if (line.size() <= key.size() + 3u || line.substr(0u, key.size()) != key || line[key.size()] != '=')
    return false;
  std::size_t at = key.size() + 1u;
  if (!ParseQuotedToken(line, at, out))
    return false;
  return at == line.size();
}

bool IsSHA256Token(std::string_view value)
{
  if (value.size() != 64u)
    return false;
  for (const char character : value)
    if (!((character >= '0' && character <= '9') || (character >= 'a' && character <= 'f')))
      return false;
  return true;
}

Core::Status ParseSummary(std::string_view text, ConversionLimits limits, ParsedSummary& out)
{
  const std::vector<std::string_view> lines = SplitLines(text);
  if (lines.empty() || lines[0] != "ct-conversion-summary-v1")
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                "conversion summary header does not match the supported schema");
  if (lines.size() < 3u)
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format", "conversion summary is incomplete");
  if (!ParseSummaryField(lines[1], "revision", out.revision) || !IsSHA256Token(out.revision))
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                "conversion summary revision identity is malformed");
  if (!ParseSummaryField(lines[2], "converter", out.converter) || out.converter.empty())
    return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                "conversion summary converter identity is malformed");
  std::set<std::string> seenPaths;
  for (std::size_t lineIndex = 3u; lineIndex < lines.size(); ++lineIndex)
  {
    const std::string_view line = lines[lineIndex];
    if (line.empty())
      continue;
    if (line.size() < 10u || line.substr(0u, 9u) != "artifact ")
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                  "conversion summary artifact line is malformed");
    std::size_t at = 9u;
    std::string path;
    if (!ParseQuotedToken(line, at, path) || at >= line.size() || line[at] != ' ')
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                  "conversion summary artifact path is malformed");
    ++at;
    std::string hash;
    if (!ParseQuotedToken(line, at, hash) || at != line.size() || !IsSafeOutputRelativePath(path) ||
        !IsSHA256Token(hash) || !seenPaths.insert(path).second)
      return Fail(Core::ErrorCategory::MalformedInput, "conversion.summary_format",
                  "conversion summary artifact entry is malformed");
    out.artifacts.emplace_back(std::move(path), std::move(hash));
    if (out.artifacts.size() > limits.maxOutputFiles)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.summary_limit",
                  "conversion summary artifact count exceeds the configured limit");
  }
  return Core::Status::Ok();
}

} // namespace

const char* ToString(ConverterPublicationDisposition disposition) noexcept
{
  switch (disposition)
  {
    case ConverterPublicationDisposition::RefusedBeforeStaging:
      return "refused_before_staging";
    case ConverterPublicationDisposition::FailedBeforeDestinationModified:
      return "failed_before_destination_modified";
    case ConverterPublicationDisposition::FailedPreviousRestored:
      return "failed_previous_restored";
    case ConverterPublicationDisposition::FailedPreviousNotRestored:
      return "failed_previous_not_restored";
    case ConverterPublicationDisposition::PublishedCleanupIncomplete:
      return "published_cleanup_incomplete";
    case ConverterPublicationDisposition::Published:
      return "published";
  }
  return "refused_before_staging";
}

bool IsSafeOutputRelativePath(std::string_view relativePath) noexcept
{
  if (relativePath.empty() || relativePath.size() > 128u || relativePath.front() == '/' || relativePath.back() == '/')
    return false;
  std::size_t start = 0;
  while (start <= relativePath.size())
  {
    const std::size_t end = relativePath.find('/', start);
    const std::string_view part =
      end == std::string_view::npos ? relativePath.substr(start) : relativePath.substr(start, end - start);
    if (part.empty() || part == "." || part == "..")
      return false;
    for (const char character : part)
    {
      const bool allowed = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                           (character >= '0' && character <= '9') || character == '_' || character == '-' ||
                           character == '.';
      if (!allowed)
        return false;
    }
    if (end == std::string_view::npos)
      break;
    start = end + 1u;
  }
  return true;
}

Core::Status ValidateNativeContentRoot(const std::filesystem::path& root, ConversionLimits limits,
                                       ConversionOutcome& out)
{
  std::error_code error;
  const std::filesystem::file_status rootStatus = std::filesystem::symlink_status(root, error);
  if (error || !std::filesystem::exists(rootStatus) || std::filesystem::is_symlink(rootStatus) ||
      !std::filesystem::is_directory(rootStatus))
    return Fail(Core::ErrorCategory::Validation, "conversion.invalid_root",
                "native content root is not a non-symlink directory");
  CT::ContentIO::AuthoredContentSet content;
  if (Core::Status status = CT::ContentIO::IngestAuthoredContentDirectory(root, content); !status)
    return status;
  std::set<std::string> nativeIDs;
  std::size_t totalDefinitions = 0;
  for (const CT::ContentIO::AuthoredContentFile& file : content.files)
  {
    if (file.package.definitions.size() > limits.maxNativeDefinitionsPerPackage)
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.native_package_limit",
                  "native package definition count exceeds the configured limit");
    for (const CT::Content::ContentDefinition& definition : file.package.definitions)
    {
      const std::string id = CT::Content::DefinitionID(definition).Canonical();
      if (!nativeIDs.insert(id).second)
        return Fail(Core::ErrorCategory::Validation, "conversion.duplicate_native_identity",
                    "native package set declares a duplicate definition identity");
      ++totalDefinitions;
    }
  }
  if (totalDefinitions > limits.maxNativeDefinitionsTotal)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.native_total_limit",
                "native definition count exceeds the configured limit");
  CT::Content::ContentID campaignID;
  std::size_t campaignCount = 0;
  for (const CT::ContentIO::AuthoredContentFile& file : content.files)
  {
    for (const CT::Content::ContentDefinition& definition : file.package.definitions)
    {
      const CT::Content::ContentID& id = CT::Content::DefinitionID(definition);
      if (id.Family().Value() == "campaign.definition" && id.LocalName().Value() == "us_reference")
      {
        campaignID = id;
        ++campaignCount;
      }
    }
  }
  if (campaignCount != 1u)
    return Fail(Core::ErrorCategory::Validation, "conversion.campaign_identity",
                "native package set must declare exactly one converted campaign definition");
  std::shared_ptr<const CT::Content::ResolvedContent> resolvedContent;
  if (Core::Status status = CT::ContentIO::ResolveAuthoredCampaign(content.catalog, campaignID, resolvedContent);
      !status)
    return status;

  std::string provenanceText;
  std::string coverageText;
  std::string diagnosticsText;
  std::string summaryText;
  const std::filesystem::path metadataRoot = root / "conversion";
  if (Core::Status status =
        ReadBoundedRegularFile(metadataRoot / "provenance.ctprov", MaxMetadataFileBytes, provenanceText);
      !status)
    return status;
  if (Core::Status status = ReadBoundedRegularFile(metadataRoot / "coverage.ctcov", MaxMetadataFileBytes, coverageText);
      !status)
    return status;
  if (Core::Status status =
        ReadBoundedRegularFile(metadataRoot / "diagnostics.ctdiag", MaxMetadataFileBytes, diagnosticsText);
      !status)
    return status;
  if (Core::Status status =
        ReadBoundedRegularFile(metadataRoot / "summary.ctsummary", MaxMetadataFileBytes, summaryText);
      !status)
    return status;

  ConversionReport report;
  if (Core::Status status = ParseProvenance(provenanceText, limits, report); !status)
    return status;
  if (Core::Status status = ParseCoverage(coverageText, limits, report); !status)
    return status;
  ConversionReport diagnosticsReport;
  if (Core::Status status = ParseDiagnostics(diagnosticsText, limits, diagnosticsReport); !status)
    return status;
  if (diagnosticsReport.revisionSHA256 != report.revisionSHA256)
    return Fail(Core::ErrorCategory::Validation, "conversion.metadata_revision_mismatch",
                "diagnostic revision identity does not match provenance");
  report.diagnostics = std::move(diagnosticsReport.diagnostics);
  ParsedSummary summary;
  if (Core::Status status = ParseSummary(summaryText, limits, summary); !status)
    return status;
  if (summary.revision != report.revisionSHA256)
    return Fail(Core::ErrorCategory::Validation, "conversion.summary_revision_mismatch",
                "conversion summary revision identity does not match provenance");
  if (summary.converter != report.converterVersion)
    return Fail(Core::ErrorCategory::Validation, "conversion.summary_converter_mismatch",
                "conversion summary converter identity does not match provenance");
  if (Core::Status status = ValidateProvenanceCoverage(report, nativeIDs, limits); !status)
    return status;

  const std::filesystem::path canonicalRoot = NormalizePath(root);
  for (const auto& [relativePath, originalHash] : summary.artifacts)
  {
    const std::filesystem::path artifactPath = root / std::filesystem::path(relativePath);
    std::error_code artifactError;
    const std::filesystem::file_status artifactStatus = std::filesystem::symlink_status(artifactPath, artifactError);
    if (artifactError || !std::filesystem::exists(artifactStatus) || std::filesystem::is_symlink(artifactStatus) ||
        !std::filesystem::is_regular_file(artifactStatus))
    {
      ModifiedArtifact modified;
      modified.path = relativePath;
      modified.originalSHA256 = originalHash;
      modified.present = false;
      out.modifiedArtifacts.push_back(std::move(modified));
      continue;
    }
    const std::filesystem::path canonicalArtifact = NormalizePath(artifactPath);
    if (!IsWithin(canonicalArtifact, canonicalRoot) || canonicalArtifact == canonicalRoot)
      return Fail(Core::ErrorCategory::Validation, "conversion.summary_path_unsafe",
                  "converted artifact path escapes the content root");
    std::string artifactContent;
    if (Core::Status status = ReadBoundedRegularFile(artifactPath, limits.maxOutputBytes, artifactContent); !status)
      return status;
    ModifiedArtifact modified;
    modified.path = relativePath;
    modified.originalSHA256 = originalHash;
    modified.currentSHA256 = CalculateSHA256(std::span<const std::uint8_t>(
      reinterpret_cast<const std::uint8_t*>(artifactContent.data()), artifactContent.size()));
    modified.present = true;
    if (modified.currentSHA256 != modified.originalSHA256)
      out.modifiedArtifacts.push_back(std::move(modified));
  }
  out.report = std::move(report);
  out.resolvedContent = std::move(resolvedContent);
  out.nativeIDs = std::move(nativeIDs);
  return Core::Status::Ok();
}

Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath, const std::filesystem::path& outRoot,
                                   bool replaceExisting, ConversionLimits limits, ConversionOutcome& out,
                                   const ConversionOptions& options, const ConversionFaultInjector& faults)
{
  out = ConversionOutcome{};
  std::filesystem::path destination;
  if (Core::Status status = PrepareDestination(romPath, outRoot, replaceExisting, destination); !status)
  {
    const bool previousAtDestination = IsExistingDirectory(outRoot);
    out.publication.status = status;
    out.publication.disposition = ConverterPublicationDisposition::RefusedBeforeStaging;
    out.publication.previousAtDestination = previousAtDestination;
    out.publication.previousRecoverable = previousAtDestination;
    return status;
  }
  const bool destinationExistedBeforeStaging = IsExistingDirectory(destination);
  std::filesystem::path recoverableBackup;
  if (FindRecoverableBackup(destination.parent_path(), DestinationToken(destination), recoverableBackup))
  {
    Core::Status status = Fail(Core::ErrorCategory::Refused, "conversion.recovery_required",
                               "recoverable backup artifact remains for the destination; recover or remove it before "
                               "retrying");
    out.publication.status = status;
    out.publication.disposition = ConverterPublicationDisposition::RefusedBeforeStaging;
    out.publication.previousAtDestination = destinationExistedBeforeStaging;
    out.publication.previousRecoverable = true;
    out.publication.recoverableBackupPath = recoverableBackup.string();
    out.publication.recoveryRecommended = true;
    return status;
  }
  const auto failBeforeDestinationModified = [&](Core::Status status, bool stagingRemains = false,
                                                 const std::filesystem::path& stagePath = {}) -> Core::Status
  {
    out.publication.status = status;
    out.publication.disposition = ConverterPublicationDisposition::FailedBeforeDestinationModified;
    out.publication.previousAtDestination = destinationExistedBeforeStaging;
    out.publication.previousRecoverable = destinationExistedBeforeStaging;
    out.publication.stagingArtifactsRemain = stagingRemains;
    out.publication.stagingPath = stagingRemains ? stagePath.string() : std::string();
    out.publication.cleanupComplete = !stagingRemains;
    out.publication.recoveryRecommended = stagingRemains;
    return status;
  };
  const auto cleanupStage = [&](const std::filesystem::path& stagePath) -> bool
  {
    if (faults.Contains(ConversionFault::CleanupStaging))
      return false;
    return RemoveDirectory(stagePath);
  };

  ROMIdentification identification;
  ROMReader reader;
  if (Core::Status status = ROMReader::Open(romPath, limits, options, identification, reader); !status)
  {
    out.identification = identification;
    return failBeforeDestinationModified(status);
  }
  out.identification = identification;
  out.descriptorName = reader.Descriptor().name;
  SemanticModel model;
  ConversionReport report;
  report.revisionSHA256 = identification.source.sha256;
  report.converterVersion = std::string(ConverterVersion);
  if (Core::Status status = ExtractSemantics(reader, limits, model, report); !status)
    return failBeforeDestinationModified(status);
  CompatibilityStatus finalStatus = CompatibilityStatus::Compatible;
  {
    bool partial = false;
    bool unsupported = false;
    for (const DiagnosticEntry& entry : report.diagnostics)
      if (entry.category == DiagnosticCategory::MalformedInput ||
          entry.category == DiagnosticCategory::UnresolvedReference ||
          entry.category == DiagnosticCategory::ResourceExhausted)
        partial = true;
      else if (entry.category == DiagnosticCategory::KnownUnsupportedConstruct ||
               entry.category == DiagnosticCategory::UnknownSourceConstruct ||
               entry.category == DiagnosticCategory::MissingSemanticMapping ||
               entry.category == DiagnosticCategory::MissingNativeCapability ||
               entry.category == DiagnosticCategory::UnsupportedRevision)
        unsupported = true;
    for (const CoverageRow& row : report.coverage)
      if (row.refused > 0u || row.unsupported > 0u)
        unsupported = true;
    if (partial)
      finalStatus = CompatibilityStatus::PartiallyCompatible;
    else if (unsupported)
      finalStatus = CompatibilityStatus::CompatibleWithUnsupportedConstructs;
  }
  out.identification.compatibility.status = finalStatus;
  if (!options.allowPartialConversion && finalStatus != CompatibilityStatus::Compatible)
    return failBeforeDestinationModified(Fail(Core::ErrorCategory::Validation, "conversion.partial_refused",
                                              "strict conversion refused unsupported or partial content constructs"));
  std::map<std::string, std::string> files;
  if (Core::Status status = EmitNativeContent(model, reader.Descriptor(), limits, report, files); !status)
    return failBeforeDestinationModified(status);
  std::string provenanceText;
  std::string coverageText;
  std::string diagnosticsText;
  if (Core::Status status = SerializeProvenance(report, provenanceText); !status)
    return failBeforeDestinationModified(status);
  if (Core::Status status = SerializeCoverage(report, coverageText); !status)
    return failBeforeDestinationModified(status);
  if (Core::Status status = SerializeDiagnostics(report, diagnosticsText); !status)
    return failBeforeDestinationModified(status);
  files["conversion/provenance.ctprov"] = std::move(provenanceText);
  files["conversion/coverage.ctcov"] = std::move(coverageText);
  files["conversion/diagnostics.ctdiag"] = std::move(diagnosticsText);

  report.artifactHashes.clear();
  for (const auto& [relativePath, content] : files)
  {
    if (!IsSafeOutputRelativePath(relativePath))
      return failBeforeDestinationModified(Fail(Core::ErrorCategory::Validation, "conversion.output_path_unsafe",
                                                "generated output relative path is unsafe"));
    const std::string bytes = content;
    report.artifactHashes.emplace_back(
      relativePath, CalculateSHA256(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                                                  bytes.size())));
  }
  const std::string summary = SummaryText(report);
  files["conversion/summary.ctsummary"] = summary;
  if (files.size() > limits.maxOutputFiles)
    return failBeforeDestinationModified(Fail(Core::ErrorCategory::ResourceExhausted, "conversion.output_file_limit",
                                              "output file count exceeds the configured limit"));
  std::uint64_t totalBytes = 0;
  for (const auto& [relativePath, content] : files)
  {
    if (content.size() > limits.maxOutputBytes || totalBytes > limits.maxOutputBytes - content.size())
      return failBeforeDestinationModified(Fail(Core::ErrorCategory::ResourceExhausted, "conversion.output_bytes_limit",
                                                "total output size exceeds the configured limit"));
    totalBytes += content.size();
  }

  const std::filesystem::path parent = destination.parent_path();
  std::error_code error;
  std::filesystem::create_directories(parent, error);
  if (error)
    return failBeforeDestinationModified(
      Fail(Core::ErrorCategory::Refused, "conversion.output_parent_failed", "cannot create output parent directory"));
  std::filesystem::path stagePath;
  const std::string processToken = std::to_string(static_cast<long long>(::getpid()));
  if (faults.Contains(ConversionFault::StagingCreate))
    return failBeforeDestinationModified(
      Fail(Core::ErrorCategory::Refused, "conversion.staging_failed", "cannot create unique staging directory"));
  for (int attempt = 0; attempt < 1000; ++attempt)
  {
    stagePath = parent / (std::string(StagingPrefix) + processToken + "-" + std::to_string(attempt));
    error.clear();
    if (std::filesystem::create_directory(stagePath, error))
      break;
    const bool existsNow = std::filesystem::exists(stagePath, error);
    if (!existsNow)
      return failBeforeDestinationModified(
        Fail(Core::ErrorCategory::Refused, "conversion.staging_failed", "cannot create unique staging directory"));
    stagePath.clear();
  }
  if (stagePath.empty())
    return failBeforeDestinationModified(Fail(Core::ErrorCategory::ResourceExhausted, "conversion.staging_failed",
                                              "cannot allocate a unique staging directory name"));

  for (const auto& [relativePath, content] : files)
  {
    if (Core::Status status = WriteStagedFile(stagePath, relativePath, content); !status)
    {
      const bool stagingRemains = !cleanupStage(stagePath);
      return failBeforeDestinationModified(status, stagingRemains, stagePath);
    }
  }
  if (faults.Contains(ConversionFault::InvalidStagedData))
  {
    for (const auto& [relativePath, content] : files)
    {
      static_cast<void>(content);
      if (relativePath.size() > 6u && relativePath.compare(relativePath.size() - 6u, 6u, ".ctpkg") == 0)
      {
        if (Core::Status status = WriteStagedFile(stagePath, relativePath, "invalid staged content\n"); !status)
        {
          const bool stagingRemains = !cleanupStage(stagePath);
          return failBeforeDestinationModified(status, stagingRemains, stagePath);
        }
        break;
      }
    }
  }
  std::vector<std::pair<std::string, std::string>> artifactHashes = report.artifactHashes;
  ConversionOutcome validation;
  if (Core::Status status = ValidateNativeContentRoot(stagePath, limits, validation); !status)
  {
    const bool stagingRemains = !cleanupStage(stagePath);
    return failBeforeDestinationModified(status, stagingRemains, stagePath);
  }

  const auto populateOutcome = [&]()
  {
    out.identification = identification;
    out.identification.compatibility.status = finalStatus;
    out.descriptorName = reader.Descriptor().name;
    out.report = std::move(validation.report);
    out.report.artifactHashes = std::move(artifactHashes);
    out.resolvedContent = std::move(validation.resolvedContent);
    out.nativeIDs = std::move(validation.nativeIDs);
    out.modifiedArtifacts = std::move(validation.modifiedArtifacts);
    out.outputFiles.clear();
    for (const auto& [relativePath, content] : files)
    {
      static_cast<void>(content);
      out.outputFiles.push_back(relativePath);
    }
  };

  const bool destinationExists = IsExistingDirectory(destination);
  if (destinationExists)
  {
    if (!replaceExisting || !IsExistingDirectory(destination))
    {
      const bool stagingRemains = !cleanupStage(stagePath);
      return failBeforeDestinationModified(Fail(Core::ErrorCategory::Refused, "conversion.output_exists",
                                                "output directory already exists and replacement is not allowed"),
                                           stagingRemains, stagePath);
    }
    std::filesystem::path backupPath;
    bool backupCreated = false;
    if (!faults.Contains(ConversionFault::BackupRename))
    {
      const std::string token = DestinationToken(destination);
      for (int attempt = 0; attempt < 1000; ++attempt)
      {
        backupPath = parent / (std::string(BackupPrefix) + processToken + "-" + std::to_string(attempt) + "-" + token);
        error.clear();
        std::filesystem::rename(destination, backupPath, error);
        if (!error)
        {
          backupCreated = true;
          break;
        }
        if (error != std::errc::file_exists && error != std::errc::directory_not_empty)
          break;
      }
    }
    if (!backupCreated)
    {
      const bool stagingRemains = !cleanupStage(stagePath);
      return failBeforeDestinationModified(Fail(Core::ErrorCategory::Refused, "conversion.backup_rename_failed",
                                                "cannot move the existing output directory aside"),
                                           stagingRemains, stagePath);
    }
    const bool failPublish =
      faults.Contains(ConversionFault::PublishRename) || faults.Contains(ConversionFault::RestoreRename);
    error.clear();
    if (!failPublish)
      std::filesystem::rename(stagePath, destination, error);
    const bool publishFailed = failPublish || static_cast<bool>(error);
    if (publishFailed)
    {
      bool restored = false;
      if (!faults.Contains(ConversionFault::RestoreRename))
      {
        std::error_code restoreError;
        std::filesystem::rename(backupPath, destination, restoreError);
        restored = !restoreError;
      }
      const bool stagingRemains = !cleanupStage(stagePath);
      ConverterPublicationResult publication;
      publication.previousMoved = true;
      publication.previousRestored = restored;
      publication.previousAtDestination = restored;
      publication.previousRecoverable = true;
      publication.recoveryRecommended = !restored || stagingRemains;
      publication.stagingArtifactsRemain = stagingRemains;
      publication.stagingPath = stagingRemains ? stagePath.string() : std::string();
      publication.cleanupComplete = !stagingRemains;
      Core::Status status;
      if (restored)
      {
        publication.disposition = ConverterPublicationDisposition::FailedPreviousRestored;
        status = Fail(Core::ErrorCategory::Refused, "conversion.publish_failed",
                      "cannot publish the validated staging directory; the previous output directory was restored");
      }
      else
      {
        publication.disposition = ConverterPublicationDisposition::FailedPreviousNotRestored;
        publication.recoverableBackupPath = backupPath.string();
        publication.recoveryRecommended = true;
        status = Fail(Core::ErrorCategory::Refused, "conversion.restore_failed",
                      "cannot publish the validated staging directory and the previous output directory remains at "
                      "the backup path");
      }
      publication.status = status;
      out.publication = std::move(publication);
      return status;
    }
    const bool backupCleanupFailed = faults.Contains(ConversionFault::CleanupBackup) || !RemoveDirectory(backupPath);
    populateOutcome();
    if (backupCleanupFailed)
    {
      Core::Status status = Fail(Core::ErrorCategory::Refused, "conversion.cleanup_failed",
                                 "converted content was published but the previous output directory backup could not "
                                 "be removed");
      out.publication.status = status;
      out.publication.disposition = ConverterPublicationDisposition::PublishedCleanupIncomplete;
      out.publication.newArtifactPublished = true;
      out.publication.previousMoved = true;
      out.publication.previousAtDestination = false;
      out.publication.previousRecoverable = true;
      out.publication.recoverableBackupPath = backupPath.string();
      out.publication.cleanupComplete = false;
      out.publication.recoveryRecommended = true;
      return status;
    }
    out.publication.status = Core::Status::Ok();
    out.publication.disposition = ConverterPublicationDisposition::Published;
    out.publication.newArtifactPublished = true;
    out.publication.previousMoved = true;
    out.publication.previousAtDestination = false;
    out.publication.previousRecoverable = false;
    out.publication.cleanupComplete = true;
    return Core::Status::Ok();
  }

  const bool failPublish = faults.Contains(ConversionFault::PublishRename);
  error.clear();
  if (!failPublish)
    std::filesystem::rename(stagePath, destination, error);
  if (failPublish || static_cast<bool>(error))
  {
    const bool stagingRemains = !cleanupStage(stagePath);
    return failBeforeDestinationModified(
      Fail(Core::ErrorCategory::Refused, "conversion.publish_failed", "cannot publish the validated staging directory"),
      stagingRemains, stagePath);
  }
  populateOutcome();
  out.publication.status = Core::Status::Ok();
  out.publication.disposition = ConverterPublicationDisposition::Published;
  out.publication.newArtifactPublished = true;
  out.publication.previousAtDestination = false;
  out.publication.previousRecoverable = false;
  out.publication.cleanupComplete = true;
  return Core::Status::Ok();
}

} // namespace CT::Conversion
