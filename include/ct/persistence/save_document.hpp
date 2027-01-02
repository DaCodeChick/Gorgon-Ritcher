#pragma once

#include <ct/campaign/campaign_session.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/package.hpp>
#include <ct/content/persistence_definition.hpp>
#include <ct/content/resolved_content.hpp>
#include <ct/core/status.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/// @brief Provisional M9 semantic save representation, parsing and validation.
namespace CT::Persistence
{

/// @brief Current preliminary save schema version (`ct-save-v1`).
inline constexpr std::uint32_t SaveSchemaVersion = 1u;
/// @brief Current semantic campaign state schema version.
inline constexpr std::uint32_t CampaignStateSchemaVersion = 1u;
/// @brief Canonical save format token.
inline constexpr std::string_view SaveFormatToken = "ct-save-v1";

/// @brief Configurable defensive bounds for saves, parsing and migration.
///
/// Defaults are implementation/security bounds, not original-game capacities.
struct SaveLimits final
{
  /// Maximum accepted serialized save bytes.
  std::size_t maxFileBytes{4u * 1024u * 1024u};
  /// Maximum accepted byte length of one logical line.
  std::size_t maxLineBytes{64u * 1024u};
  /// Maximum package records in one envelope.
  std::size_t maxPackages{256};
  /// Maximum namespaced sections in one save.
  std::size_t maxSections{64};
  /// Maximum fields in one namespaced section.
  std::size_t maxFieldsPerSection{64};
  /// Maximum total fields across all namespaced sections.
  std::size_t maxTotalFields{4096};
  /// Maximum byte length of a general persisted string.
  std::size_t maxStringBytes{4096};
  /// Maximum items in any persisted collection (entities, roster, RNG, contexts).
  std::size_t maxCollectionItems{8192};
  /// Maximum required content reference records.
  std::size_t maxReferences{4096};
  /// Maximum event contexts in terminal history.
  std::size_t maxEventContexts{512};
  /// Maximum operations in one authored migration definition.
  std::size_t maxMigrationOperations{128};
  /// Maximum migration chain edges across all resolved chains.
  std::size_t maxMigrationChainLength{16};
  /// Maximum bounded migration work units.
  std::size_t maxMigrationWork{10000};
  /// Maximum recovery artifacts inspected per slot.
  std::size_t maxRecoveryArtifacts{16};
  /// Maximum aggregate diagnostic text bytes retained in reports.
  std::size_t maxDiagnosticBytes{4096};
};

/// @brief Active or retained-inactive lifecycle of one namespaced state section.
enum class NamespaceSectionState : std::uint8_t
{
  /// Section is owned by an active destination package and restored.
  Active,
  /// Section is retained without activation because its owner is absent/incompatible.
  Inactive,
};

/// @brief Returns the canonical token for a namespace section lifecycle state.
[[nodiscard]] const char* ToString(NamespaceSectionState state) noexcept;

/// @brief Typed value stored in a namespaced state field.
using NamespaceFieldValue = std::variant<std::int64_t, bool, std::string, Content::ContentID>;

/// @brief One named, typed field in a namespaced state section.
struct NamespaceField final
{
  /// Lowercase field name unique within the section.
  std::string name{};
  /// Typed value.
  NamespaceFieldValue value{std::int64_t{0}};

  friend bool operator==(const NamespaceField&, const NamespaceField&) = default;
};

/// @brief One versioned namespaced package state section.
struct NamespaceSection final
{
  /// Stable namespace identity.
  Content::ContentNamespace nameSpace{};
  /// Owner package identity.
  Content::PackageID ownerPackage{};
  /// Historical package version that owned this section when its state was transferred or
  /// last active; absent only for legacy input whose provenance cannot be recovered.
  std::optional<Content::PackageVersion> ownerPackageVersion{};
  /// Positive schema version.
  std::uint32_t schemaVersion{1};
  /// Active/inactive retained lifecycle state.
  NamespaceSectionState state{NamespaceSectionState::Active};
  /// Fields in canonical name order.
  std::vector<NamespaceField> fields{};

  friend bool operator==(const NamespaceSection&, const NamespaceSection&) = default;
};

/// @brief Selected package identity/version record in a save envelope.
struct SavePackageRecord final
{
  /// Package identity.
  Content::PackageID id{};
  /// Package version.
  Content::PackageVersion version{};

  friend bool operator==(const SavePackageRecord&, const SavePackageRecord&) = default;
};

/// @brief Versioned save envelope metadata. No version domain is interchangeable.
struct SaveEnvelope final
{
  /// Preliminary save schema version; must equal `SaveSchemaVersion`.
  std::uint32_t saveSchemaVersion{SaveSchemaVersion};
  /// Semantic campaign state schema version.
  std::uint32_t campaignStateSchemaVersion{CampaignStateSchemaVersion};
  /// Informational engine version; does not decide compatibility.
  std::string engineVersion{};
  /// Campaign definition identity.
  Content::ContentID campaignID{};
  /// Resolved semantic content revision evidence.
  std::string contentRevision{};
  /// FNV-1a 64-bit semantic content fingerprint evidence.
  std::uint64_t contentFingerprint{0};
  /// Selected resolution profile name.
  std::string profileName{};
  /// Selected persistence profile version.
  std::uint32_t profileVersion{0};
  /// Sorted selected package records.
  std::vector<SavePackageRecord> packages{};
  /// Sorted required typed content references.
  std::vector<Content::ContentReference> requiredReferences{};
  /// Validated monotonically assigned save generation for publication/recovery.
  std::uint64_t generation{0};

  friend bool operator==(const SaveEnvelope&, const SaveEnvelope&) = default;
};

/// @brief Complete semantic save document: envelope, domain state and namespaced sections.
struct SaveDocument final
{
  /// Save envelope metadata.
  SaveEnvelope envelope{};
  /// Authoritative campaign semantic state transfer value.
  Campaign::CampaignPersistentState campaign{};
  /// Namespaced package state sections in canonical namespace order.
  std::vector<NamespaceSection> sections{};

  friend bool operator==(const SaveDocument&, const SaveDocument&) = default;
};

/// @brief Validates serialized canonical document structure and local semantic
/// consistency without requiring destination content.
/// @param document Document to validate.
/// @param limits Bounds.
/// @return Status::Ok(); validation/`save.invalid_document` and related stable codes;
/// resource_exhausted/`save.limit_exceeded` when a configured bound is exceeded.
[[nodiscard]] Core::Status ValidateSaveDocument(const SaveDocument& document, const SaveLimits& limits = {});

/// @brief Serializes a validated document as canonical `ct-save-v1` text with integrity.
/// @param document Document to serialize.
/// @param out Receives canonical text only on success; unchanged on error.
/// @param limits Bounds.
/// @return Status::Ok(); validation or resource status from validation/serialization.
[[nodiscard]] Core::Status SerializeSaveDocument(const SaveDocument& document, std::string& out,
                                                 const SaveLimits& limits = {});

/// @brief Defensively parses `ct-save-v1` text into a document.
/// @param text Save text; CRLF line endings are normalized for integrity calculation.
/// @param out Receives the parsed document only on success; unchanged on error.
/// @param limits Bounds.
/// @return Status::Ok(); unsupported/`save.unsupported_version`; malformed_input/
/// `save.malformed`, `save.duplicate_field`, `save.duplicate_section`,
/// `save.unknown_tag`, `save.integrity_mismatch`; validation from document validation;
/// resource_exhausted/`save.limit_exceeded`.
[[nodiscard]] Core::Status ParseSaveDocument(std::string_view text, SaveDocument& out, const SaveLimits& limits = {});

/// @brief Returns the highest schema version declared by a package for a namespace.
/// @return Positive schema version, or zero when no schema is declared.
[[nodiscard]] std::uint32_t LatestSchemaVersion(const Content::ContentPackage& package,
                                                const Content::ContentNamespace& nameSpace) noexcept;

/// @brief Finds a package schema declaration by namespace and version.
/// @return Pointer owned by the package, or null when absent.
[[nodiscard]] const Content::PersistenceSchemaDefinition* FindSchema(const Content::ContentPackage& package,
                                                                     const Content::ContentNamespace& nameSpace,
                                                                     std::uint32_t version) noexcept;

/// @brief Validates a namespaced section's fields against a schema declaration.
/// @param section Section to validate (namespace/version/state checked separately).
/// @param schema Destination schema.
/// @param limits Bounds.
/// @return Status::Ok(); validation/`save.invalid_section_payload`,
/// `save.incompatible_family` or resource_exhausted/`save.limit_exceeded`.
[[nodiscard]] Core::Status ValidateSectionAgainstSchema(const NamespaceSection& section,
                                                        const Content::PersistenceSchemaDefinition& schema,
                                                        const SaveLimits& limits = {});

/// @brief Creates an active namespaced section validated against the package's latest schema.
/// @param resolved Selected resolved content.
/// @param catalog Validated content catalog.
/// @param ownerPackage Selected package identity owning the namespace.
/// @param nameSpace Namespace to create.
/// @param fields Explicit field values; must match the schema exactly.
/// @param out Receives the validated section only on success; unchanged on error.
/// @param limits Bounds.
/// @return Status::Ok(); validation/`save.namespace_not_owned`,
/// `save.missing_schema`, schema payload statuses or resource limits.
[[nodiscard]] Core::Status
CreateNamespaceSection(const Content::ResolvedContent& resolved, const Content::PackageCatalog& catalog,
                       const Content::PackageID& ownerPackage, const Content::ContentNamespace& nameSpace,
                       std::vector<NamespaceField> fields, NamespaceSection& out, const SaveLimits& limits = {});

/// @brief Availability of a typed required content reference in resolved content.
enum class ReferenceAvailability : std::uint8_t
{
  /// Target exists with the expected content family.
  Available,
  /// No active top-level or battle-profile nested declaration exists.
  Missing,
  /// A top-level target exists but its family differs from the expected family.
  FamilyMismatch,
};

/// @brief Classifies a typed reference against active resolved definitions, including
/// battle-profile nested attribute, status, action, equipment, character and encounter
/// declarations.
/// @param resolved Selected resolved content.
/// @param reference Typed reference to classify.
/// @return Availability classification.
[[nodiscard]] ReferenceAvailability CheckResolvedReference(const Content::ResolvedContent& resolved,
                                                           const Content::ContentReference& reference) noexcept;

/// @brief Recomputes canonical required content references from campaign state and active
/// sections.
/// @param campaign Campaign persistent state.
/// @param sections Namespaced sections; inactive sections contribute retention-only state.
/// @param resolved Destination/selected resolved content used for schema family lookup.
/// @param catalog Destination/selected content catalog.
/// @param out Receives sorted unique references only on success; unchanged on error.
/// @param limits Bounds.
/// @return Status::Ok(); validation/`save.invalid_section_payload` or resource status.
[[nodiscard]] Core::Status RecomputeRequiredReferences(const Campaign::CampaignPersistentState& campaign,
                                                       const std::vector<NamespaceSection>& sections,
                                                       const Content::ResolvedContent& resolved,
                                                       const Content::PackageCatalog& catalog,
                                                       std::vector<Content::ContentReference>& out,
                                                       const SaveLimits& limits = {});

} // namespace CT::Persistence
