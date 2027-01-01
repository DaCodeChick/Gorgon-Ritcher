#pragma once

#include <ct/content/definition.hpp>
#include <ct/content/identity.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @brief Immutable resolved content and provenance results.
namespace ct::content
{

class PackageCatalog;
struct ContentProfile;
struct ResolutionOptions;

/// @brief Final availability status of a base content identity after composition.
enum class DefinitionStatus : std::uint8_t
{
  /// Definition is active and present in the resolved graph.
  resolved,
  /// Definition was explicitly disabled and is absent from the resolved graph.
  disabled,
  /// Definition was explicitly removed and is absent from the resolved graph.
  removed,
};

/// @brief Returns the canonical lowercase definition status name.
[[nodiscard]] const char* to_string(DefinitionStatus status) noexcept;

/// @brief One provenance history operation recorded for a base content identity.
enum class CompositionHistoryOperation : std::uint8_t
{
  /// Base definition added by its owning package.
  add,
  /// Definition payload explicitly replaced.
  replace,
  /// Definition payload explicitly overlaid.
  overlay,
  /// Definition explicitly disabled.
  disable,
  /// Definition explicitly removed.
  remove,
};

/// @brief Returns the canonical lowercase history operation name.
[[nodiscard]] const char* to_string(CompositionHistoryOperation operation) noexcept;

/// @brief Contributor attribution and operation record for one history step.
///
/// The history is ordered by dependency application order, starting with `add`.
/// Contributor identifiers are attribution, not unique keys: multiple packages and
/// multiple history entries may share one contributor and every entry is retained.
struct CompositionHistoryEntry final
{
  /// Contributor that authored or modified the definition at this step.
  ContributorId contributor{};
  /// Package that supplied the definition or operation.
  PackageId package{};
  /// Version of the contributing package.
  PackageVersion version{};
  /// Operation performed.
  CompositionHistoryOperation operation{CompositionHistoryOperation::add};

  friend bool operator==(const CompositionHistoryEntry&, const CompositionHistoryEntry&) = default;
};

/// @brief Recorded dependency edge choice for one selected package.
struct ResolvedDependencyRecord final
{
  /// Referenced dependency package identity.
  PackageId id{};
  /// Version constraint declared by the depending package.
  VersionConstraint constraint{};
  /// Whether the dependency was declared optional.
  bool optional{false};
  /// Whether resolution selected the dependency (false for an absent optional dependency).
  bool selected{false};

  friend bool operator==(const ResolvedDependencyRecord&, const ResolvedDependencyRecord&) = default;
};

/// @brief Reproducibility record for one selected package.
///
/// Records ordered application position through the vector order in `ResolvedContent`.
/// Owned namespaces and dependency records are canonicalized by sorted order so package
/// declaration order is not semantically significant.
struct ResolvedPackageRecord final
{
  /// Package identifier.
  PackageId id{};
  /// Selected package version.
  PackageVersion version{};
  /// Package contributor attribution.
  ContributorId contributor{};
  /// Declared owned namespaces in sorted order.
  std::vector<ContentNamespace> owned_namespaces{};
  /// Declared dependency choices in sorted order.
  std::vector<ResolvedDependencyRecord> dependencies{};
  /// Optional source provenance; absent for ordinary authored content.
  std::optional<SourceOrigin> source_origin{};

  friend bool operator==(const ResolvedPackageRecord&, const ResolvedPackageRecord&) = default;
};

/// @brief Active resolved definition with its contributor history.
struct ResolvedDefinition final
{
  /// Resolved typed definition payload.
  SyntheticDefinition definition{};
  /// Ordered composition history; first entry is always the base `add`.
  std::vector<CompositionHistoryEntry> history{};

  friend bool operator==(const ResolvedDefinition&, const ResolvedDefinition&) = default;
};

/// @brief Final composition record for a known base identity, including disabled/removed.
struct DefinitionProvenance final
{
  /// Base semantic identity.
  ContentId id{};
  /// Final availability status.
  DefinitionStatus status{DefinitionStatus::resolved};
  /// Full ordered composition history for this identity.
  std::vector<CompositionHistoryEntry> history{};

  friend bool operator==(const DefinitionProvenance&, const DefinitionProvenance&) = default;
};

/// @brief Immutable resolved graph, canonical traces and contributor provenance.
///
/// Produced only by `resolve_content` on success. The object cannot be modified after
/// construction; consumers hold it through `std::shared_ptr<const ResolvedContent>` and
/// simulation binds the shared owner. Independent resolved content objects coexist
/// without shared mutable state or global registries. Semantic identity and provenance
/// are separated:
/// - `semantic_text()` and `semantic_fingerprint()` cover only resolved identities and
///   typed definition values/references, excluding profile, package selections,
///   contributors, source origins, ordering inputs and composition history.
/// - `provenance_text()` and `provenance_fingerprint()` cover the canonical
///   `ct-content-trace-v1` reproducibility trace including profile, ordered selected
///   packages/versions/dependencies, resolved definitions and full composition history.
/// - `revision()` is `ct-content-v1-<16 uppercase hex>` derived from
///   `semantic_fingerprint()`; semantically equivalent resolved graphs share a revision
///   even when their provenance differs.
///
/// All accessors are thread-safe for concurrent reads because no mutation exists after
/// construction. Lookup uses sorted binary search and returns pointers valid for this
/// object's lifetime.
class ResolvedContent final
{
public:
  ResolvedContent(const ResolvedContent&) = delete;
  ResolvedContent& operator=(const ResolvedContent&) = delete;
  ResolvedContent(ResolvedContent&&) = delete;
  ResolvedContent& operator=(ResolvedContent&&) = delete;

  /// @brief Returns the semantic revision `ct-content-v1-<16 uppercase hex>`.
  [[nodiscard]] const std::string& revision() const noexcept { return revision_; }
  /// @brief Returns canonical semantic text excluding all provenance metadata.
  [[nodiscard]] const std::string& semantic_text() const noexcept { return semantic_text_; }
  /// @brief Returns canonical provenance trace text (`ct-content-trace-v1`).
  [[nodiscard]] const std::string& provenance_text() const noexcept { return provenance_text_; }
  /// @brief Returns FNV-1a 64 fingerprint of `semantic_text()`.
  [[nodiscard]] std::uint64_t semantic_fingerprint() const noexcept { return semantic_fingerprint_; }
  /// @brief Returns FNV-1a 64 fingerprint of `provenance_text()`.
  [[nodiscard]] std::uint64_t provenance_fingerprint() const noexcept { return provenance_fingerprint_; }
  /// @brief Returns the profile name used for resolution (provenance only).
  [[nodiscard]] const std::string& profile_name() const noexcept { return profile_name_; }
  /// @brief Returns selected packages in dependency-first deterministic application order.
  [[nodiscard]] const std::vector<ResolvedPackageRecord>& packages() const noexcept { return packages_; }
  /// @brief Returns active definitions sorted by semantic identity.
  [[nodiscard]] const std::vector<ResolvedDefinition>& definitions() const noexcept { return definitions_; }
  /// @brief Returns provenance records for all base identities sorted by semantic identity.
  [[nodiscard]] const std::vector<DefinitionProvenance>& provenance_records() const noexcept
  {
    return provenance_records_;
  }
  /// @brief Returns the number of active resolved definitions.
  [[nodiscard]] std::size_t definition_count() const noexcept { return definitions_.size(); }

  /// @brief Finds an active resolved definition by semantic identity.
  /// @param id Identity to search.
  /// @return Pointer to the definition owned by this object, or null if absent/disabled/removed.
  [[nodiscard]] const SyntheticDefinition* find(const ContentId& id) const noexcept;
  /// @brief Finds an active synthetic trait definition.
  /// @param id Identity to search.
  /// @return Pointer owned by this object, or null when absent or not a trait.
  [[nodiscard]] const SyntheticTraitDefinition* find_trait(const ContentId& id) const noexcept;
  /// @brief Finds an active synthetic option definition.
  /// @param id Identity to search.
  /// @return Pointer owned by this object, or null when absent or not an option.
  [[nodiscard]] const SyntheticOptionDefinition* find_option(const ContentId& id) const noexcept;
  /// @brief Finds the provenance record for a base identity, including disabled/removed.
  /// @param id Base identity to search.
  /// @return Pointer owned by this object, or null when the identity was never added.
  [[nodiscard]] const DefinitionProvenance* provenance(const ContentId& id) const noexcept;

private:
  ResolvedContent(std::string profile_name, std::vector<ResolvedPackageRecord> packages,
                  std::vector<ResolvedDefinition> definitions, std::vector<DefinitionProvenance> provenance_records,
                  std::string semantic_text, std::string provenance_text);

  std::string profile_name_{};
  std::vector<ResolvedPackageRecord> packages_{};
  std::vector<ResolvedDefinition> definitions_{};
  std::vector<DefinitionProvenance> provenance_records_{};
  std::string semantic_text_{};
  std::string provenance_text_{};
  std::uint64_t semantic_fingerprint_{0};
  std::uint64_t provenance_fingerprint_{0};
  std::string revision_{};

  friend core::Status resolve_content(const PackageCatalog&, const ContentProfile&,
                                      std::shared_ptr<const ResolvedContent>&, const ResolutionOptions&);
};

} // namespace ct::content
