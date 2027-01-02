#pragma once

#include <ct/content/package.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>
#include <ct/persistence/save_document.hpp>

#include <cstdint>
#include <string>
#include <vector>

/// @brief Explicit destination compatibility evaluation and bounded transactional migration.
namespace CT::Persistence
{

/// @brief Structured outcome of evaluating a save against destination content.
enum class CompatibilityDisposition : std::uint8_t
{
  /// Saved state matches destination content, profile and schemas without migration.
  DirectlyCompatible,
  /// Saved state requires and permits a bounded migration chain.
  CompatibleAfterMigration,
  /// Loadable state with removed package sections retained inactive without activation.
  InactiveStateRetained,
  /// Required content identity is missing, disabled, removed or has no replacement.
  MissingRequiredContent,
  /// Save envelope or state schema version is unsupported by destination declarations.
  UnsupportedSchema,
  /// Version transition is a future/downgrade or otherwise incompatible version state.
  IncompatibleVersion,
  /// More than one migration path or replacement declaration matches.
  AmbiguousMigration,
  /// No migration path exists between source and destination schema versions.
  MissingMigration,
  /// Migration chain revisits a namespace/version state.
  CyclicMigration,
  /// Migration chain or work exceeds configured bounds.
  MigrationResourceExhausted,
  /// Destination profile is absent, changed or has an unsupported version.
  UnsupportedProfileTransition,
  /// Saved payload, destination validation or migration operation produced invalid state.
  InvalidSavedState,
};

/// @brief Returns the canonical token for a compatibility disposition.
[[nodiscard]] const char* ToString(CompatibilityDisposition disposition) noexcept;

/// @brief Reports whether a disposition permits loading into a fresh session.
[[nodiscard]] bool IsLoadable(CompatibilityDisposition disposition) noexcept;

/// @brief Bounded outcome report for one compatibility evaluation.
struct CompatibilityReport final
{
  /// Final structured disposition.
  CompatibilityDisposition disposition{CompatibilityDisposition::InvalidSavedState};
  /// True only when disposition is directly loadable or loadable after migration/retention.
  bool loadable{false};
  /// True when at least one schema migration step was executed.
  bool migrated{false};
  /// True when at least one inactive section was retained without activation.
  bool inactiveRetained{false};
  /// Migration step descriptions in deterministic execution order.
  std::vector<std::string> migrationSteps{};
  /// Bounded structured diagnostics (failures and retention notices).
  std::vector<Core::Diagnostic> diagnostics{};

  friend bool operator==(const CompatibilityReport&, const CompatibilityReport&) = default;
};

/// @brief Evaluates compatibility, executes bounded migration on isolated candidate state and
/// validates the destination candidate.
///
/// The source document, active sessions and source save file are never mutated. On a
/// loadable disposition the destination candidate is written to `out`; on refusal `out`
/// is unchanged and a status with the primary diagnostic is returned. `outReport` always
/// receives the structured disposition, bounded diagnostics and migration steps.
/// @param source Defensively parsed source save document.
/// @param resolved Destination selected resolved content.
/// @param catalog Destination validated package catalog.
/// @param out Receives the validated candidate only on success; unchanged otherwise.
/// @param outReport Receives the compatibility report.
/// @param limits Bounds for validation and migration work.
/// @return Status::Ok() when loadable and `out` is set; otherwise the primary diagnostic.
[[nodiscard]] Core::Status PrepareSaveForLoad(const SaveDocument& source, const Content::ResolvedContent& resolved,
                                              const Content::PackageCatalog& catalog, SaveDocument& out,
                                              CompatibilityReport& outReport, const SaveLimits& limits = {});

} // namespace CT::Persistence
