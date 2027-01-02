#include "converter.hpp"
#include "converter_internal.hpp"
#include "provenance.hpp"

#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content_io/authored_content.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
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

void CleanupDirectory(const std::filesystem::path& path)
{
  std::error_code error;
  std::filesystem::remove_all(path, error);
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

} // namespace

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
  if (Core::Status status = CT::Content::ContentID::Parse("ct.us.core:campaign.definition/us_reference", campaignID);
      !status)
    return status;
  std::shared_ptr<const CT::Content::ResolvedContent> resolvedContent;
  if (Core::Status status = CT::ContentIO::ResolveAuthoredCampaign(content.catalog, campaignID, resolvedContent);
      !status)
    return status;

  std::string provenanceText;
  std::string coverageText;
  std::string diagnosticsText;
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
  if (Core::Status status = ValidateProvenanceCoverage(report, nativeIDs, limits); !status)
    return status;
  out.report = std::move(report);
  out.resolvedContent = std::move(resolvedContent);
  out.nativeIDs = std::move(nativeIDs);
  return Core::Status::Ok();
}

Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath, const std::filesystem::path& outRoot,
                                   bool replaceExisting, ConversionLimits limits, ConversionOutcome& out)
{
  return ConvertROMToDirectory(romPath, outRoot, replaceExisting, limits, out, SupportedRevisions());
}

Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath, const std::filesystem::path& outRoot,
                                   bool replaceExisting, ConversionLimits limits, ConversionOutcome& out,
                                   std::span<const ROMRevisionSpec> catalog)
{
  out = ConversionOutcome{};
  std::filesystem::path destination;
  if (Core::Status status = PrepareDestination(romPath, outRoot, replaceExisting, destination); !status)
    return status;
  RevisionIdentification identification;
  ROMReader reader;
  if (Core::Status status = ROMReader::OpenAuthorized(romPath, limits, identification, reader, catalog); !status)
  {
    out.identification = identification;
    return status;
  }
  out.identification = identification;
  SemanticModel model;
  ConversionReport report;
  report.revisionSHA256 = identification.sha256;
  report.converterVersion = std::string(ConverterVersion);
  if (Core::Status status = ExtractSemantics(reader, limits, model, report); !status)
    return status;
  std::map<std::string, std::string> files;
  if (Core::Status status = EmitNativeContent(model, limits, report, files); !status)
    return status;
  std::string provenanceText;
  std::string coverageText;
  std::string diagnosticsText;
  if (Core::Status status = SerializeProvenance(report, provenanceText); !status)
    return status;
  if (Core::Status status = SerializeCoverage(report, coverageText); !status)
    return status;
  if (Core::Status status = SerializeDiagnostics(report, diagnosticsText); !status)
    return status;
  files["conversion/provenance.ctprov"] = std::move(provenanceText);
  files["conversion/coverage.ctcov"] = std::move(coverageText);
  files["conversion/diagnostics.ctdiag"] = std::move(diagnosticsText);

  report.artifactHashes.clear();
  for (const auto& [relativePath, content] : files)
  {
    if (!IsSafeOutputRelativePath(relativePath))
      return Fail(Core::ErrorCategory::Validation, "conversion.output_path_unsafe",
                  "generated output relative path is unsafe");
    const std::string bytes = content;
    report.artifactHashes.emplace_back(
      relativePath, CalculateSHA256(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                                                  bytes.size())));
  }
  const std::string summary = SummaryText(report);
  files["conversion/summary.ctsummary"] = summary;
  if (files.size() > limits.maxOutputFiles)
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.output_file_limit",
                "output file count exceeds the configured limit");
  std::uint64_t totalBytes = 0;
  for (const auto& [relativePath, content] : files)
  {
    if (content.size() > limits.maxOutputBytes || totalBytes > limits.maxOutputBytes - content.size())
      return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.output_bytes_limit",
                  "total output size exceeds the configured limit");
    totalBytes += content.size();
  }

  const std::filesystem::path parent = destination.parent_path();
  std::error_code error;
  std::filesystem::create_directories(parent, error);
  if (error)
    return Fail(Core::ErrorCategory::Refused, "conversion.output_parent_failed",
                "cannot create output parent directory");
  std::filesystem::path stagePath;
  const std::string processToken = std::to_string(static_cast<long long>(::getpid()));
  for (int attempt = 0; attempt < 1000; ++attempt)
  {
    stagePath = parent / (".ctconvert-stage-" + processToken + "-" + std::to_string(attempt));
    error.clear();
    if (std::filesystem::create_directory(stagePath, error))
      break;
    const bool existsNow = std::filesystem::exists(stagePath, error);
    if (!existsNow)
      return Fail(Core::ErrorCategory::Refused, "conversion.staging_failed", "cannot create unique staging directory");
    stagePath.clear();
  }
  if (stagePath.empty())
    return Fail(Core::ErrorCategory::ResourceExhausted, "conversion.staging_failed",
                "cannot allocate a unique staging directory name");

  for (const auto& [relativePath, content] : files)
  {
    if (Core::Status status = WriteStagedFile(stagePath, relativePath, content); !status)
    {
      CleanupDirectory(stagePath);
      return status;
    }
  }
  std::vector<std::pair<std::string, std::string>> artifactHashes = report.artifactHashes;
  ConversionOutcome validation;
  if (Core::Status status = ValidateNativeContentRoot(stagePath, limits, validation); !status)
  {
    CleanupDirectory(stagePath);
    return status;
  }

  bool createdDestination = false;
  std::filesystem::path backupPath;
  const std::filesystem::file_status destinationStatus = std::filesystem::symlink_status(destination, error);
  const bool destinationExists = !error && std::filesystem::exists(destinationStatus);
  if (destinationExists)
  {
    if (!replaceExisting || std::filesystem::is_symlink(destinationStatus) ||
        !std::filesystem::is_directory(destinationStatus))
    {
      CleanupDirectory(stagePath);
      return Fail(Core::ErrorCategory::Refused, "conversion.output_exists",
                  "output directory already exists and replacement is not allowed");
    }
    bool backupCreated = false;
    for (int attempt = 0; attempt < 1000; ++attempt)
    {
      backupPath = parent / (".ctconvert-backup-" + processToken + "-" + std::to_string(attempt));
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
    if (!backupCreated)
    {
      CleanupDirectory(stagePath);
      return Fail(Core::ErrorCategory::Refused, "conversion.publish_failed",
                  "cannot move the existing output directory aside");
    }
    error.clear();
    std::filesystem::rename(stagePath, destination, error);
    if (error)
    {
      std::error_code restoreError;
      std::filesystem::rename(backupPath, destination, restoreError);
      CleanupDirectory(stagePath);
      return Fail(Core::ErrorCategory::Refused, "conversion.publish_failed",
                  "cannot publish the validated staging directory");
    }
    CleanupDirectory(backupPath);
  }
  else
  {
    error.clear();
    std::filesystem::rename(stagePath, destination, error);
    if (error)
    {
      CleanupDirectory(stagePath);
      return Fail(Core::ErrorCategory::Refused, "conversion.publish_failed",
                  "cannot publish the validated staging directory");
    }
    createdDestination = true;
  }
  (void)createdDestination;

  out.report = std::move(validation.report);
  out.report.artifactHashes = std::move(artifactHashes);
  out.resolvedContent = std::move(validation.resolvedContent);
  out.nativeIDs = std::move(validation.nativeIDs);
  out.outputFiles.clear();
  for (const auto& [relativePath, content] : files)
  {
    static_cast<void>(content);
    out.outputFiles.push_back(relativePath);
  }
  return Core::Status::Ok();
}

} // namespace CT::Conversion
