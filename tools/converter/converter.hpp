#pragma once

#include "conversion_types.hpp"
#include "ir.hpp"
#include "rom.hpp"

#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

/// @brief Public offline converter operations shared by the executable and verification.
namespace CT::Conversion
{

/// @brief Exact outcome class of one converter publication attempt.
enum class ConverterPublicationDisposition : std::uint8_t
{
  /// Publication was refused before any staging directory was created.
  RefusedBeforeStaging,
  /// Staging, extraction or validation failed while the destination stayed unmodified.
  FailedBeforeDestinationModified,
  /// The previous destination was moved, publication failed and restoration succeeded.
  FailedPreviousRestored,
  /// The previous destination was moved, publication failed and restoration failed.
  FailedPreviousNotRestored,
  /// The new artifact was published, but temporary cleanup did not complete.
  PublishedCleanupIncomplete,
  /// The new artifact was published and temporary cleanup completed.
  Published,
};

/// @brief Returns the stable lowercase token for a converter publication disposition.
[[nodiscard]] const char* ToString(ConverterPublicationDisposition disposition) noexcept;

/// @brief One converted artifact whose current bytes differ from its original conversion hash.
struct ModifiedArtifact final
{
  /// @brief Safe relative path of the modified artifact.
  std::string path{};
  /// @brief SHA-256 recorded by the original conversion summary.
  std::string originalSHA256{};
  /// @brief Current SHA-256 when the artifact exists, otherwise empty.
  std::string currentSHA256{};
  /// @brief True when the recorded artifact path still exists as a regular non-symlink file.
  bool present{false};
};

/// @brief Structured result of crossing or failing before the converter publication boundary.
struct ConverterPublicationResult final
{
  /// @brief Operation status; carries the structured diagnostic when not ok.
  Core::Status status{};
  /// @brief Explicit publication disposition.
  ConverterPublicationDisposition disposition{ConverterPublicationDisposition::RefusedBeforeStaging};
  /// @brief True exactly when the validated staging directory became the destination.
  bool newArtifactPublished{false};
  /// @brief True when the previous destination was moved to a backup path.
  bool previousMoved{false};
  /// @brief True when a moved previous destination was restored to the destination path.
  bool previousRestored{false};
  /// @brief True when the destination path currently contains the previous or existing content.
  bool previousAtDestination{false};
  /// @brief True when a previous artifact remains available at the destination or a backup path.
  bool previousRecoverable{false};
  /// @brief Actual recoverable backup directory path when one remains; empty otherwise.
  std::string recoverableBackupPath{};
  /// @brief True when staging artifacts remain on disk after this operation.
  bool stagingArtifactsRemain{false};
  /// @brief Actual remaining staging directory path when one remains; empty otherwise.
  std::string stagingPath{};
  /// @brief False when staging or backup cleanup did not complete.
  bool cleanupComplete{true};
  /// @brief True when explicit recovery or cleanup is recommended before retrying.
  bool recoveryRecommended{false};
  /// @brief True when a retry could overwrite recoverable content; false when retries are refused.
  bool retryMayOverwriteRecoverable{false};
};

/// @brief Narrowly scoped publication failure injection points used by verification tests.
enum class ConversionFault : std::uint8_t
{
  /// No injected failure.
  None,
  /// Fail before creating a staging directory.
  StagingCreate,
  /// Corrupt a staged native package before staged validation.
  InvalidStagedData,
  /// Fail before moving an existing destination to its backup path.
  BackupRename,
  /// Fail before renaming the validated staging directory to the destination.
  PublishRename,
  /// Fail the restoration rename after a failed publication rename.
  RestoreRename,
  /// Fail removing the previous backup after successful publication.
  CleanupBackup,
  /// Fail removing a staging directory on an error path.
  CleanupStaging,
};

/// @brief Converter fault-injection configuration. Defaults disable all injection.
struct ConversionFaultInjector final
{
  /// Independent fault points to inject; may be combined for failure-path cleanup tests.
  std::vector<ConversionFault> faults{};
  /// @brief Returns true when the specified fault point is enabled.
  [[nodiscard]] bool Contains(ConversionFault fault) const noexcept
  {
    for (const ConversionFault entry : faults)
      if (entry == fault)
        return true;
    return false;
  }
};

/// @brief Complete result of one conversion or validation operation.
struct ConversionOutcome final
{
  /// @brief Input identity record when a source image was examined.
  RevisionIdentification identification{};
  /// @brief Provenance, coverage, diagnostic and artifact-hash metadata.
  ConversionReport report{};
  /// @brief Resolved native campaign content, when validation completed.
  std::shared_ptr<const CT::Content::ResolvedContent> resolvedContent{};
  /// @brief Native definition identities present in the validated package set.
  std::set<std::string> nativeIDs{};
  /// @brief Relative output files written by the operation.
  std::vector<std::string> outputFiles{};
  /// @brief Converted artifacts whose bytes differ from the original conversion summary hashes.
  std::vector<ModifiedArtifact> modifiedArtifacts{};
  /// @brief Structured publication outcome; populated for every conversion attempt.
  ConverterPublicationResult publication{};
};

/// @brief Reports whether a generated relative output path is safe and portable.
[[nodiscard]] bool IsSafeOutputRelativePath(std::string_view relativePath) noexcept;

/// @brief Extracts supported semantic families from one verified source image.
[[nodiscard]] Core::Status ExtractSemantics(const ROMReader& reader, ConversionLimits limits, SemanticModel& out,
                                            ConversionReport& report);

/// @brief Emits deterministic native package files and provenance from a semantic model.
[[nodiscard]] Core::Status EmitNativeContent(const SemanticModel& model, ConversionLimits limits,
                                             ConversionReport& report, std::map<std::string, std::string>& outFiles);

/// @brief Validates an emitted native content directory without access to a source image.
[[nodiscard]] Core::Status ValidateNativeContentRoot(const std::filesystem::path& root, ConversionLimits limits,
                                                     ConversionOutcome& out);

/// @brief Converts the authorized local image into a staged, validated, published output directory.
[[nodiscard]] Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath,
                                                 const std::filesystem::path& outRoot, bool replaceExisting,
                                                 ConversionLimits limits, ConversionOutcome& out,
                                                 const ConversionFaultInjector& faults = {});
/// @brief Converts an image verified against an explicit revision catalog through the same pipeline.
///
/// The command-line converter always uses the production catalog containing the single authorized US
/// revision. This overload exists for independently authored synthetic fixtures and explicit verification.
[[nodiscard]] Core::Status ConvertROMToDirectory(const std::filesystem::path& romPath,
                                                 const std::filesystem::path& outRoot, bool replaceExisting,
                                                 ConversionLimits limits, ConversionOutcome& out,
                                                 std::span<const ROMRevisionSpec> catalog,
                                                 const ConversionFaultInjector& faults = {});

} // namespace CT::Conversion
