#pragma once

#include <ct/content/identity.hpp>
#include <ct/core/status.hpp>
#include <ct/persistence/save_document.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// @brief Slot-scoped save publication, bounded inspection and interrupted-operation recovery.
namespace CT::Persistence
{

/// @brief Maximum byte length of a save slot token.
inline constexpr std::size_t MaxSlotTokenLength = 48u;
/// @brief Name of the active save file inside one slot directory.
inline constexpr std::string_view CurrentSaveFileName = "current.save";
/// @brief Name of the previous-generation backup file inside one slot directory.
inline constexpr std::string_view PreviousSaveFileName = "previous.save";
/// @brief Prefix of uncommitted staging files; cleanup never promotes these files.
inline constexpr std::string_view StagingFilePrefix = ".stage-";

/// @brief Narrowly scoped storage failure injection points used by verification tests.
enum class StorageFault : std::uint8_t
{
  /// No injected failure.
  None,
  /// Fail before creating a staging file.
  CreateStaging,
  /// Write a bounded prefix of staged bytes, then fail.
  PartialWrite,
  /// Fail before writing staged bytes.
  Write,
  /// Fail before flushing staged file contents.
  SyncFile,
  /// Fail before renaming the active save to the previous-generation backup.
  BackupRename,
  /// Fail before renaming the staged file to the active save name.
  PublishRename,
  /// Fail before removing abandoned staging artifacts.
  Cleanup,
  /// Corrupt staged bytes after writing so staged validation fails.
  InvalidStagedData,
  /// Fail after publication at directory synchronization.
  DirectorySync,
};

/// @brief Fault-injection configuration. Defaults disable all injection.
struct StorageFaultInjector final
{
  /// Injected fault point.
  StorageFault fault{StorageFault::None};
  /// Prefix byte count for `PartialWrite`.
  std::size_t partialBytes{8u};
};

/// @brief Storage operation options and defensive bounds.
struct StorageOptions final
{
  /// Save and recovery resource bounds.
  SaveLimits limits{};
  /// Test-only fault injector; ordinary callers leave defaults.
  StorageFaultInjector faults{};
};

/// @brief Recovery outcome classification and diagnostics.
struct RecoveryReport final
{
  /// Action taken by this recovery invocation.
  enum class Action : std::uint8_t
  {
    /// No publication action was needed.
    None,
    /// Abandoned staging artifacts were removed while the active save stayed valid.
    CleanedStaging,
    /// A validated previous backup was promoted to the active save name.
    PromotedPrevious,
  };

  /// Action taken by this invocation.
  Action action{Action::None};
  /// True when a previous backup was promoted or staging artifacts were cleaned.
  bool recovered{false};
  /// False when staging cleanup failed after current state was already valid.
  bool cleanupComplete{true};
  /// Validated active generation after this invocation when available.
  std::uint64_t generation{0};
  /// Artifact names inspected or retained, bounded by recovery limits.
  std::vector<std::string> artifacts{};
  /// Bounded structured diagnostics.
  std::vector<Core::Diagnostic> diagnostics{};

  friend bool operator==(const RecoveryReport&, const RecoveryReport&) = default;
};

/// @brief One inspected artifact in a slot directory.
struct SlotArtifactInfo final
{
  /// File name inside the slot directory.
  std::string name{};
  /// Artifact classification: `current`, `previous` or `staging`.
  std::string kind{};
  /// True when the artifact was a regular file and parsed/validated for this campaign.
  bool valid{false};
  /// True when the artifact was a symbolic link and was never followed.
  bool symlink{false};
  /// Parsed save generation when valid.
  std::uint64_t generation{0};
  /// Stable artifact failure code when invalid; empty when valid.
  std::string code{};
};

/// @brief Structured read-only inspection result for one slot.
struct SlotInspection final
{
  /// True when the active save file exists.
  bool hasCurrent{false};
  /// True when the active save validated for the requested campaign.
  bool currentValid{false};
  /// True when the previous backup exists.
  bool hasPrevious{false};
  /// True when the previous backup validated for the requested campaign.
  bool previousValid{false};
  /// Parsed generation of the active save when valid.
  std::uint64_t generation{0};
  /// Parsed campaign identity of the active save when valid.
  Content::ContentID campaignID{};
  /// Active save profile name when valid.
  std::string profileName{};
  /// Active save profile version when valid.
  std::uint32_t profileVersion{0};
  /// Active save content revision when valid.
  std::string contentRevision{};
  /// Active save file size in bytes when present and readable.
  std::uint64_t sizeBytes{0};
  /// Inspected artifacts in deterministic name order.
  std::vector<SlotArtifactInfo> artifacts{};
  /// Bounded diagnostics describing invalid artifacts.
  std::vector<Core::Diagnostic> diagnostics{};
};

/// @brief Validates a save slot token.
/// @param slot Lowercase token of 1..48 ASCII letters/digits/underscore/hyphen starting with
/// a lowercase letter or digit.
/// @return Status::Ok(); validation/`save.invalid_slot` for invalid or unsafe tokens.
[[nodiscard]] Core::Status ValidateSlotToken(std::string_view slot);

/// @brief Builds the deterministic slot directory path below a trusted save root.
///
/// The campaign identity is hex-encoded by component and the slot token is validated,
/// so distinct campaign identities and slots cannot collide through path syntax.
/// @param root Trusted save root path.
/// @param campaignID Campaign definition identity.
/// @param slot Save slot token.
/// @param out Receives the path only on success; unchanged on error.
/// @return Status::Ok(); validation/`save.invalid_slot` or `save.invalid_campaign`.
[[nodiscard]] Core::Status BuildSlotDirectory(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                              std::string_view slot, std::filesystem::path& out);

/// @brief Publishes one validated save document to a slot using staged flush and atomic renames.
///
/// The previous active save is preserved as `previous.save` before the staged file is
/// atomically renamed to `current.save`. A failed write, flush, backup rename or publish
/// rename preserves the previous valid save active or recoverable. Directory fsync is
/// attempted where supported; the distinction between atomic visibility, process
/// interruption recovery and filesystem durability is documented in the M9 report.
/// @param root Trusted save root path.
/// @param campaignID Expected campaign identity; must equal the document campaign identity.
/// @param slot Validated save slot token.
/// @param document Validated save document; its generation is replaced by the next
/// monotonically assigned slot generation before serialization.
/// @param outGeneration Receives the published generation only on success; unchanged otherwise.
/// @param options Limits and optional fault injector.
/// @return Status::Ok(); validation/`save.campaign_mismatch`, `save.invalid_slot`,
/// `save.symlink_refused`, `save.recovery_required`, `save.slot_locked`, storage failure
/// codes for create/write/sync/rename/cleanup, or resource limits. A directory sync
/// failure after the publish rename reports `save.directory_sync_failed` although the new
/// current save is already visible and the previous backup remains valid.
[[nodiscard]] Core::Status SaveToSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                      std::string_view slot, SaveDocument document, std::uint64_t& outGeneration,
                                      const StorageOptions& options = {});

/// @brief Loads and validates the active save file of a slot without mutating it.
/// @param root Trusted save root path.
/// @param campaignID Expected campaign identity; mismatch is refused.
/// @param slot Save slot token.
/// @param out Receives the parsed document only on success; unchanged on error.
/// @param options Limits.
/// @return Status::Ok(); `save.missing_slot`, `save.missing_save`, `save.slot_locked`,
/// `save.symlink_refused`, parse/validation/integrity errors, `save.campaign_mismatch` or
/// resource limits.
[[nodiscard]] Core::Status LoadFromSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                        std::string_view slot, SaveDocument& out, const StorageOptions& options = {});

/// @brief Inspects current, previous and staged artifacts of one slot without mutation.
/// @param root Trusted save root path.
/// @param campaignID Expected campaign identity for validating artifacts.
/// @param slot Save slot token.
/// @param out Receives the structured inspection.
/// @param options Limits.
/// @return Status::Ok() when the slot directory exists and inspection ran; refusal codes
/// for missing slot, locking, symlinks or resource bounds.
[[nodiscard]] Core::Status InspectSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                       std::string_view slot, SlotInspection& out, const StorageOptions& options = {});

/// @brief Deterministically recovers a slot from interrupted publication artifacts.
///
/// Recovery uses validated generations parsed from save envelopes, never modification
/// timestamps. Valid uncommitted staging files are never promoted into active state. A
/// valid backup is promoted atomically only when the active save is absent or invalid and
/// no newer/conflicting valid active artifact exists. The operation is bounded, idempotent
/// and leaves corrupt artifacts untouched when no valid save exists.
/// @param root Trusted save root path.
/// @param campaignID Expected campaign identity for artifact validation.
/// @param slot Save slot token.
/// @param outReport Receives the structured recovery report.
/// @param options Limits and optional fault injector.
/// @return Status::Ok() when a valid active save is present (possibly promoted or with
/// staging cleaned); `save.no_valid_save`, `save.uncommitted_staging_only`,
/// `save.recovery_ambiguous`, `save.symlink_refused`, fault-injection codes,
/// `save.cleanup_failed` after prior promotion, or resource limits.
[[nodiscard]] Core::Status RecoverSlot(const std::filesystem::path& root, const Content::ContentID& campaignID,
                                       std::string_view slot, RecoveryReport& outReport,
                                       const StorageOptions& options = {});

} // namespace CT::Persistence
