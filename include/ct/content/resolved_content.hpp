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
namespace CT::Content
{

class PackageCatalog;
struct ContentProfile;
struct ResolutionOptions;

/// @brief Final availability status of a base content identity after composition.
enum class DefinitionStatus : std::uint8_t
{
  /// Definition is active and present in the resolved graph.
  Resolved,
  /// Definition was explicitly disabled and is absent from the resolved graph.
  Disabled,
  /// Definition was explicitly removed and is absent from the resolved graph.
  Removed,
};

/// @brief Returns the canonical lowercase definition status name.
[[nodiscard]] const char* ToString(DefinitionStatus status) noexcept;

/// @brief One provenance history operation recorded for a base content identity.
enum class CompositionHistoryOperation : std::uint8_t
{
  /// Base definition added by its owning package.
  Add,
  /// Definition payload explicitly replaced.
  Replace,
  /// Definition payload explicitly overlaid.
  Overlay,
  /// Definition explicitly disabled.
  Disable,
  /// Definition explicitly removed.
  Remove,
};

/// @brief Returns the canonical lowercase history operation name.
[[nodiscard]] const char* ToString(CompositionHistoryOperation operation) noexcept;

/// @brief Contributor attribution and operation record for one history step.
///
/// The history is ordered by dependency application order, starting with `add`.
/// Contributor identifiers are attribution, not unique keys: multiple packages and
/// multiple history entries may share one contributor and every entry is retained.
struct CompositionHistoryEntry final
{
  /// Contributor that authored or modified the definition at this step.
  ContributorID contributor{};
  /// Package that supplied the definition or operation.
  PackageID package{};
  /// Version of the contributing package.
  PackageVersion version{};
  /// Operation performed.
  CompositionHistoryOperation operation{CompositionHistoryOperation::Add};

  friend bool operator==(const CompositionHistoryEntry&, const CompositionHistoryEntry&) = default;
};

/// @brief Recorded dependency edge choice for one selected package.
struct ResolvedDependencyRecord final
{
  /// Referenced dependency package identity.
  PackageID id{};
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
  PackageID id{};
  /// Selected package version.
  PackageVersion version{};
  /// Package contributor attribution.
  ContributorID contributor{};
  /// Declared owned namespaces in sorted order.
  std::vector<ContentNamespace> ownedNamespaces{};
  /// Declared dependency choices in sorted order.
  std::vector<ResolvedDependencyRecord> dependencies{};
  /// Optional source provenance; absent for ordinary authored content.
  std::optional<SourceOrigin> sourceOrigin{};

  friend bool operator==(const ResolvedPackageRecord&, const ResolvedPackageRecord&) = default;
};

/// @brief Active resolved definition with its contributor history.
struct ResolvedDefinition final
{
  /// Resolved typed definition payload.
  ContentDefinition definition{};
  /// Ordered composition history; first entry is always the base `add`.
  std::vector<CompositionHistoryEntry> history{};

  friend bool operator==(const ResolvedDefinition&, const ResolvedDefinition&) = default;
};

/// @brief Final composition record for a known base identity, including disabled/removed.
struct DefinitionProvenance final
{
  /// Base semantic identity.
  ContentID id{};
  /// Final availability status.
  DefinitionStatus status{DefinitionStatus::Resolved};
  /// Full ordered composition history for this identity.
  std::vector<CompositionHistoryEntry> history{};

  friend bool operator==(const DefinitionProvenance&, const DefinitionProvenance&) = default;
};

/// @brief Immutable resolved graph, canonical traces and contributor provenance.
///
/// Produced only by `ResolveContent` on success. The object cannot be modified after
/// construction; consumers hold it through `std::shared_ptr<const ResolvedContent>` and
/// simulation binds the shared owner. Independent resolved content objects coexist
/// without shared mutable state or global registries. Semantic identity and provenance
/// are separated:
/// - `SemanticText()` and `SemanticFingerprint()` cover only resolved identities and
///   typed definition values/references, excluding profile, package selections,
///   contributors, source origins, ordering inputs and composition history.
/// - `ProvenanceText()` and `ProvenanceFingerprint()` cover the canonical
///   `ct-content-trace-v1` reproducibility trace including profile, ordered selected
///   packages/versions/dependencies, resolved definitions and full composition history.
/// - `Revision()` is `ct-content-v1-<16 uppercase hex>` derived from
///   `SemanticFingerprint()`; semantically equivalent resolved graphs share a revision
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
  [[nodiscard]] const std::string& Revision() const noexcept { return revision_; }
  /// @brief Returns canonical semantic text excluding all provenance metadata.
  [[nodiscard]] const std::string& SemanticText() const noexcept { return semanticText_; }
  /// @brief Returns canonical provenance trace text (`ct-content-trace-v1`).
  [[nodiscard]] const std::string& ProvenanceText() const noexcept { return provenanceText_; }
  /// @brief Returns FNV-1a 64 fingerprint of `SemanticText()`.
  [[nodiscard]] std::uint64_t SemanticFingerprint() const noexcept { return semanticFingerprint_; }
  /// @brief Returns FNV-1a 64 fingerprint of `ProvenanceText()`.
  [[nodiscard]] std::uint64_t ProvenanceFingerprint() const noexcept { return provenanceFingerprint_; }
  /// @brief Returns the profile name used for resolution (provenance only).
  [[nodiscard]] const std::string& ProfileName() const noexcept { return profileName_; }
  /// @brief Returns selected packages in dependency-first deterministic application order.
  [[nodiscard]] const std::vector<ResolvedPackageRecord>& Packages() const noexcept { return packages_; }
  /// @brief Returns active definitions sorted by semantic identity.
  [[nodiscard]] const std::vector<ResolvedDefinition>& Definitions() const noexcept { return definitions_; }
  /// @brief Returns provenance records for all base identities sorted by semantic identity.
  [[nodiscard]] const std::vector<DefinitionProvenance>& ProvenanceRecords() const noexcept
  {
    return provenanceRecords_;
  }
  /// @brief Returns the number of active resolved definitions.
  [[nodiscard]] std::size_t DefinitionCount() const noexcept { return definitions_.size(); }

  /// @brief Finds an active resolved definition by semantic identity.
  /// @param id Identity to search.
  /// @return Pointer to the definition owned by this object, or null if absent/disabled/removed.
  [[nodiscard]] const ContentDefinition* Find(const ContentID& id) const noexcept;
  /// @brief Finds an active synthetic trait definition.
  /// @param id Identity to search.
  /// @return Pointer owned by this object, or null when absent or not a trait.
  [[nodiscard]] const SyntheticTraitDefinition* FindTrait(const ContentID& id) const noexcept;
  /// @brief Finds an active synthetic option definition.
  /// @param id Identity to search.
  /// @return Pointer owned by this object, or null when absent or not an option.
  [[nodiscard]] const SyntheticOptionDefinition* FindOption(const ContentID& id) const noexcept;
  /// @brief Finds the provenance record for a base identity, including disabled/removed.
  /// @param id Base identity to search.
  /// @return Pointer owned by this object, or null when the identity was never added.
  [[nodiscard]] const DefinitionProvenance* Provenance(const ContentID& id) const noexcept;

private:
  ResolvedContent(std::string profileName, std::vector<ResolvedPackageRecord> packages,
                  std::vector<ResolvedDefinition> definitions, std::vector<DefinitionProvenance> provenanceRecords,
                  std::string semanticText, std::string provenanceText);

  std::string profileName_{};
  std::vector<ResolvedPackageRecord> packages_{};
  std::vector<ResolvedDefinition> definitions_{};
  std::vector<DefinitionProvenance> provenanceRecords_{};
  std::string semanticText_{};
  std::string provenanceText_{};
  std::uint64_t semanticFingerprint_{0};
  std::uint64_t provenanceFingerprint_{0};
  std::string revision_{};

  friend Core::Status ResolveContent(const PackageCatalog&, const ContentProfile&,
                                     std::shared_ptr<const ResolvedContent>&, const ResolutionOptions&);
};

} // namespace CT::Content
