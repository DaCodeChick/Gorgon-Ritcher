#pragma once

#include <ct/core/ascii.hpp>
#include <ct/core/status.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

/// @brief Typed content identity, package identity, version and provenance inputs.
namespace CT::Content
{

/// @brief Configurable structural and resource limits for untrusted content inputs.
///
/// The defaults are deliberately generous for authored content while bounding work and
/// allocation triggered by malformed input. They are anti-abuse limits, not limits derived
/// from any particular hardware platform. Callers may tighten or raise them explicitly;
/// token parsers reject values whose length exceeds the matching limit, and package and
/// resolution validation reject collections that exceed their matching count limits.
struct ContentLimits final
{
  /// Maximum canonical byte length of a dot-separated namespace.
  std::size_t maxNamespaceLength{128};
  /// Maximum canonical byte length of a dot-separated content family.
  std::size_t maxFamilyLength{64};
  /// Maximum canonical byte length of a local content name.
  std::size_t maxLocalNameLength{128};
  /// Maximum canonical byte length of a package identifier.
  std::size_t maxPackageIDLength{64};
  /// Maximum canonical byte length of a contributor identifier.
  std::size_t maxContributorIDLength{64};
  /// Maximum byte length of a version string or version constraint.
  std::size_t maxVersionLength{64};
  /// Maximum byte length of a definition label.
  std::size_t maxLabelLength{128};
  /// Maximum byte length of a content description.
  std::size_t maxDescriptionLength{512};
  /// Maximum byte length of a campaign input command token.
  std::size_t maxInputNameLength{32};
  /// Maximum byte length of a source-origin kind token.
  std::size_t maxOriginKindLength{32};
  /// Maximum byte length of a source-origin relative locator.
  std::size_t maxOriginLocatorLength{256};
  /// Maximum byte length of a resolution profile name.
  std::size_t maxProfileNameLength{128};
  /// Maximum number of selected packages in one resolution.
  std::size_t maxPackages{1024};
  /// Maximum number of namespaces owned by one package.
  std::size_t maxNamespacesPerPackage{64};
  /// Maximum number of definitions declared by one package.
  std::size_t maxDefinitionsPerPackage{1024};
  /// Maximum number of dependencies declared by one package.
  std::size_t maxDependenciesPerPackage{128};
  /// Maximum number of composition operations declared by one package.
  std::size_t maxOperationsPerPackage{1024};
  /// Maximum number of base definitions across selected packages.
  std::size_t maxTotalDefinitions{4096};
  /// Maximum number of content references across selected packages.
  std::size_t maxTotalReferences{16384};
  /// Maximum composition history entries retained per base content identity.
  std::size_t maxHistoryEntriesPerDefinition{64};
  /// Maximum root packages declared by one campaign definition.
  std::size_t maxCampaignRootPackages{128};
  /// Maximum initial-state entries in one campaign bootstrap definition.
  std::size_t maxBootstrapEntries{128};
  /// Maximum transitions declared by one campaign stage.
  std::size_t maxTransitionsPerStage{64};
  /// Maximum conditions in one campaign transition.
  std::size_t maxConditionsPerTransition{32};
  /// Maximum effects in one campaign transition.
  std::size_t maxEffectsPerTransition{32};
  /// Maximum byte length of a normalized relative script source path.
  std::size_t maxScriptSourcePathLength{256};
  /// Maximum byte length of a script entry function path.
  std::size_t maxScriptEntryLength{128};
  /// Maximum byte length of one capability token.
  std::size_t maxCapabilityTokenLength{64};
  /// Maximum requested capability declarations per script.
  std::size_t maxScriptCapabilities{16};
  /// Maximum byte length of an event trigger token.
  std::size_t maxEventTriggerLength{64};
  /// Maximum number of map definitions in one field world.
  std::size_t maxFieldMaps{32};
  /// Maximum number of place definitions in one field world.
  std::size_t maxFieldPlaces{64};
  /// Maximum number of actor and object definitions in one field world.
  std::size_t maxFieldEntities{256};
  /// Maximum width of one field map in cells.
  std::size_t maxFieldWidth{128};
  /// Maximum height of one field map in cells.
  std::size_t maxFieldHeight{128};
  /// Maximum cells in one field map.
  std::size_t maxFieldCells{8192};
  /// Maximum capability requirements declared by one presentation definition.
  std::size_t maxPresentationRequirements{16};
  /// Maximum palette entries in one indexed visual resource.
  std::size_t maxPresentationPalette{64};
  /// Maximum byte length of one presentation text value.
  std::size_t maxPresentationTextLength{1024};
  /// Maximum frames declared by one presentation animation.
  std::size_t maxPresentationAnimationFrames{64};
  /// Maximum layers declared by one presentation scene.
  std::size_t maxPresentationSceneLayers{64};
  /// Maximum glyph coverage ranges declared by one presentation font.
  std::size_t maxPresentationGlyphRanges{64};
  /// Maximum additional localized entries declared by one presentation text.
  std::size_t maxPresentationTextEntries{64};
  /// Maximum elements declared by one presentation UI layout.
  std::size_t maxPresentationUIElements{128};
  /// Maximum steps declared by one sequence-capable presentation audio resource.
  std::size_t maxPresentationAudioSteps{256};
  /// Maximum entries declared by one presentation audio cue timeline.
  std::size_t maxPresentationCueEntries{128};
  /// Maximum text references declared by one presentation show binding.
  std::size_t maxPresentationShowTexts{64};
  /// Maximum schema versions declared by one package.
  std::size_t maxPersistenceSchemasPerPackage{64};
  /// Maximum fields declared by one persisted schema version.
  std::size_t maxPersistenceSchemaFields{64};
  /// Maximum migrations declared by one package.
  std::size_t maxPersistenceMigrationsPerPackage{128};
  /// Maximum operations declared by one migration.
  std::size_t maxPersistenceMigrationOperations{128};
  /// Maximum explicit package replacement declarations per package.
  std::size_t maxPersistenceReplacementsPerPackage{16};
};

/// @brief Dot-separated lowercase ASCII namespace owning content identities.
///
/// The canonical form is one or more dot-separated tokens. Each token starts with a
/// lowercase ASCII letter and continues with lowercase ASCII letters, digits or
/// underscores. A namespace is a validated value type; default construction produces an
/// invalid empty value. Namespace identity is independent of storage paths, package
/// discovery order and runtime handles.
class ContentNamespace final
{
public:
  /// @brief Constructs an invalid empty namespace.
  ContentNamespace() = default;

  /// @brief Reports whether this namespace passed parsing.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical namespace text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& Value() const noexcept { return value_; }

  friend auto operator<=>(const ContentNamespace&, const ContentNamespace&) = default;

private:
  explicit ContentNamespace(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend Core::Status ParseContentNamespace(std::string_view, ContentNamespace&, const ContentLimits&);
};

/// @brief Dot-separated lowercase ASCII content family or type name.
///
/// Canonical family names use the same token rules as namespaces. The synthetic
/// fixtures use `synthetic.trait` and `synthetic.option`; the type is generic so
/// family-specific native schemas can use it without changing identity machinery.
class ContentFamily final
{
public:
  /// @brief Constructs an invalid empty family.
  ContentFamily() = default;

  /// @brief Reports whether this family passed parsing.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical family text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& Value() const noexcept { return value_; }

  friend auto operator<=>(const ContentFamily&, const ContentFamily&) = default;

private:
  explicit ContentFamily(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend Core::Status ParseContentFamily(std::string_view, ContentFamily&, const ContentLimits&);
  friend class ContentID;
};

/// @brief Lowercase ASCII local name identifying one definition within a namespace/family.
///
/// A local name is a single token starting with a lowercase ASCII letter and continuing
/// with lowercase ASCII letters, digits or underscores. It cannot contain namespace,
/// family or path separators.
class ContentLocalName final
{
public:
  /// @brief Constructs an invalid empty local name.
  ContentLocalName() = default;

  /// @brief Reports whether this local name passed parsing.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical local name text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& Value() const noexcept { return value_; }

  friend auto operator<=>(const ContentLocalName&, const ContentLocalName&) = default;

private:
  explicit ContentLocalName(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend Core::Status ParseContentLocalName(std::string_view, ContentLocalName&, const ContentLimits&);
  friend class ContentID;
};

/// @brief Typed, scoped semantic content identity.
///
/// Canonical text is `<namespace>:<family>/<local-name>`, for example
/// `starlight.schema:synthetic.trait/ember`. The triple is the semantic identity; it
/// carries no storage offset, numeric resource slot, runtime entity handle or provenance
/// metadata. Two ids are equal only when their canonical namespace, family and local
/// name are equal. Invariant: a valid id has non-empty canonical text; default
/// construction yields an invalid id with empty canonical text.
class ContentID final
{
public:
  /// @brief Constructs an invalid empty identity.
  ContentID() = default;

  /// @brief Parses canonical semantic identity text.
  /// @param text Text in `<namespace>:<family>/<local-name>` form.
  /// @param out Receives the parsed identity only on success; unchanged on error.
  /// @param limits Length limits used for each component.
  /// @return Status::Ok(); validation/`content.invalid_identity` for malformed
  /// delimiter structure, or the component diagnostic for an invalid component.
  [[nodiscard]] static Core::Status Parse(std::string_view text, ContentID& out, const ContentLimits& limits = {});

  /// @brief Reports whether this identity was successfully parsed.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !canonical_.empty(); }
  /// @brief Returns the owning namespace component.
  [[nodiscard]] constexpr const ContentNamespace& NamespaceName() const noexcept { return namespace_; }
  /// @brief Returns the content family component.
  [[nodiscard]] constexpr const ContentFamily& Family() const noexcept { return family_; }
  /// @brief Returns the local name component.
  [[nodiscard]] constexpr const ContentLocalName& LocalName() const noexcept { return localName_; }
  /// @brief Returns the canonical `<namespace>:<family>/<local-name>` text.
  [[nodiscard]] constexpr const std::string& Canonical() const noexcept { return canonical_; }

  friend auto operator<=>(const ContentID&, const ContentID&) = default;

private:
  ContentID(ContentNamespace namespaceValue, ContentFamily familyValue, ContentLocalName localValue,
            std::string canonicalValue)
      : namespace_(std::move(namespaceValue))
      , family_(std::move(familyValue))
      , localName_(std::move(localValue))
      , canonical_(std::move(canonicalValue))
  {
  }

  ContentNamespace namespace_{};
  ContentFamily family_{};
  ContentLocalName localName_{};
  std::string canonical_{};
};

/// @brief Parses a namespace string into a validated namespace value.
/// @param text Candidate namespace; must be non-empty dot-separated lowercase tokens.
/// @param out Receives the namespace only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_namespace` on malformed text.
[[nodiscard]] Core::Status ParseContentNamespace(std::string_view text, ContentNamespace& out,
                                                 const ContentLimits& limits = {});

/// @brief Parses a content family string into a validated family value.
/// @param text Candidate family; must be non-empty dot-separated lowercase tokens.
/// @param out Receives the family only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_family` on malformed text.
[[nodiscard]] Core::Status ParseContentFamily(std::string_view text, ContentFamily& out,
                                              const ContentLimits& limits = {});

/// @brief Reports whether text is a valid lowercase local content token.
/// @param text Candidate token.
/// @param limits Structural limits; uses `maxLocalNameLength`.
/// @return True for a non-empty lowercase-letter-prefixed token of lowercase letters,
/// digits and underscores within the configured length.
[[nodiscard]] constexpr bool IsValidLocalToken(std::string_view text, const ContentLimits& limits = {}) noexcept
{
  if (text.empty() || text.size() > limits.maxLocalNameLength || !Core::IsAsciiLower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
  {
    const char character = text[index];
    if (!(Core::IsAsciiLower(character) || Core::IsAsciiDigit(character) || character == '_'))
      return false;
  }
  return true;
}

/// @brief Parses a local content name into a validated value.
/// @param text Candidate local name; must be a single lowercase token.
/// @param out Receives the local name only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_local_name` on malformed text.
[[nodiscard]] Core::Status ParseContentLocalName(std::string_view text, ContentLocalName& out,
                                                 const ContentLimits& limits = {});

/// @brief Validated logical package identifier (single lowercase token).
class PackageID final
{
public:
  /// @brief Constructs an invalid empty package identifier.
  PackageID() = default;

  /// @brief Reports whether this identifier passed parsing.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical identifier text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& Value() const noexcept { return value_; }

  friend auto operator<=>(const PackageID&, const PackageID&) = default;

private:
  explicit PackageID(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend Core::Status ParsePackageID(std::string_view, PackageID&, const ContentLimits&);
};

/// @brief Parses a logical package identifier.
/// @param text Single lowercase ASCII token.
/// @param out Receives the identifier only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_package_id` on malformed text.
[[nodiscard]] Core::Status ParsePackageID(std::string_view text, PackageID& out, const ContentLimits& limits = {});

/// @brief Validated contributor identifier (single lowercase token).
class ContributorID final
{
public:
  /// @brief Constructs an invalid empty contributor identifier.
  ContributorID() = default;

  /// @brief Reports whether this identifier passed parsing.
  [[nodiscard]] constexpr bool Valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical identifier text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& Value() const noexcept { return value_; }

  friend auto operator<=>(const ContributorID&, const ContributorID&) = default;

private:
  explicit ContributorID(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend Core::Status ParseContributorID(std::string_view, ContributorID&, const ContentLimits&);
};

/// @brief Parses a contributor identifier.
/// @param text Single lowercase ASCII token.
/// @param out Receives the identifier only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_contributor` on malformed text.
[[nodiscard]] Core::Status ParseContributorID(std::string_view text, ContributorID& out,
                                              const ContentLimits& limits = {});

/// @brief Parsed unsigned three-component package version (`major.minor.patch`).
///
/// Components are non-negative decimal 64-bit integers without sign or redundant leading
/// zeros. Ordering is numeric by major, then minor, then patch. Invalid versions compare
/// equal to each other and less than every valid version.
class PackageVersion final
{
public:
  /// @brief Constructs an invalid version.
  PackageVersion() = default;

  /// @brief Parses `major.minor.patch` text without redundant leading zeros.
  /// @param text Version text.
  /// @param out Receives the parsed version only on success; unchanged on error.
  /// @param limits Byte-length limit for the version text.
  /// @return Status::Ok(); validation/`content.invalid_version` for malformed or
  /// overflowing components.
  [[nodiscard]] static Core::Status Parse(std::string_view text, PackageVersion& out, const ContentLimits& limits = {});

  /// @brief Reports whether this version was parsed successfully.
  [[nodiscard]] constexpr bool Valid() const noexcept { return valid_; }
  /// @brief Returns the major component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t Major() const noexcept { return major_; }
  /// @brief Returns the minor component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t Minor() const noexcept { return minor_; }
  /// @brief Returns the patch component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t Patch() const noexcept { return patch_; }
  /// @brief Returns canonical `major.minor.patch` text, or empty if invalid.
  [[nodiscard]] constexpr const std::string& Canonical() const noexcept { return canonical_; }

  friend auto operator<=>(const PackageVersion&, const PackageVersion&) = default;

private:
  bool valid_{false};
  std::uint64_t major_{0};
  std::uint64_t minor_{0};
  std::uint64_t patch_{0};
  std::string canonical_{};
};

/// @brief Version comparison operators supported by dependency constraints.
enum class VersionOperator : std::uint8_t
{
  /// Matches every valid candidate version.
  Any,
  /// Matches candidate versions equal to the bound.
  Equal,
  /// Matches candidate versions strictly greater than the bound.
  Greater,
  /// Matches candidate versions greater than or equal to the bound.
  GreaterEqual,
  /// Matches candidate versions strictly less than the bound.
  Less,
  /// Matches candidate versions less than or equal to the bound.
  LessEqual,
};

/// @brief Returns the canonical operator spelling (`any`, `=`, `>`, `>=`, `<`, `<=`).
[[nodiscard]] const char* ToString(VersionOperator op) noexcept;

/// @brief Single-clause version constraint (`any` or one comparison).
///
/// Grammar: `any`, a bare `major.minor.patch` (equivalent to `=version`), or one of the
/// operators `=`, `>`, `>=`, `<`, `<=` immediately followed by a version. Multiple
/// clauses and whitespace are rejected rather than interpreted heuristically.
struct VersionConstraint final
{
  /// Comparison operator; `any` ignores `version`.
  VersionOperator op{VersionOperator::Any};
  /// Bound version; valid for every operator except `any`.
  PackageVersion version{};

  /// @brief Reports whether a candidate version satisfies this constraint.
  /// @param candidate Candidate version; an invalid candidate never matches.
  /// @return True when `candidate` is valid and satisfies the operator.
  [[nodiscard]] bool Matches(const PackageVersion& candidate) const noexcept;

  /// @brief Returns canonical constraint text.
  [[nodiscard]] std::string Canonical() const;

  friend bool operator==(const VersionConstraint&, const VersionConstraint&) = default;
};

/// @brief Parses one version constraint.
/// @param text Constraint grammar text.
/// @param out Receives the constraint only on success; unchanged on error.
/// @param limits Version-length limit.
/// @return Status::Ok(); validation/`content.invalid_version_constraint` for any malformed
/// constraint grammar or invalid bound version.
[[nodiscard]] Core::Status ParseVersionConstraint(std::string_view text, VersionConstraint& out,
                                                  const ContentLimits& limits = {});

/// @brief Typed reference to a content identity with an expected content family.
///
/// `expectedFamily` is the referencing schema's declared target family (for synthetic
/// options this is `synthetic.trait`). Resolution rejects references whose expected
/// family does not match the target identity family, whose target does not exist or is
/// not visible, or whose target is disabled or removed. Identity and field types prevent
/// confusion between a content identity and other identity categories.
struct ContentReference final
{
  /// Family expected by the referencing schema.
  ContentFamily expectedFamily{};
  /// Target semantic content identity.
  ContentID target{};

  /// @brief Reports whether both reference fields have valid syntactic shape.
  /// @note Does not prove that the target exists, is visible or matches the family;
  /// those semantic checks belong to content resolution.
  [[nodiscard]] constexpr bool StructurallyValid() const noexcept { return expectedFamily.Valid() && target.Valid(); }

  friend bool operator==(const ContentReference&, const ContentReference&) = default;
};

/// @brief Optional provenance origin descriptor kept separate from semantic identity.
///
/// Authored content does not require an origin. Converted content can carry a bounded
/// kind and a safe relative forward-slash locator without requiring original assets,
/// cartridge metadata or binary structures at runtime. The locator is validated
/// structurally only; no filesystem access is performed for it.
struct SourceOrigin final
{
  /// Origin kind token such as `authored`, `converted` or `imported`.
  std::string kind{};
  /// Optional safe relative forward-slash locator; empty when unknown or not applicable.
  std::string locator{};

  friend bool operator==(const SourceOrigin&, const SourceOrigin&) = default;
};

/// @brief Validates an optional provenance origin descriptor.
/// @param origin Descriptor to validate.
/// @param limits Length limits.
/// @return Status::Ok(); validation/`content.invalid_origin` when `kind` is empty or
/// malformed, or when `locator` is non-empty and is not a safe relative forward-slash
/// path (absolute paths, backslashes, drive-like colons, `.`/`..` segments, empty
/// segments, control characters and disallowed bytes are rejected).
[[nodiscard]] Core::Status ValidateSourceOrigin(const SourceOrigin& origin, const ContentLimits& limits = {});

} // namespace CT::Content

namespace std
{

/// @brief Hash specialization for validated namespaces.
template <>
struct hash<CT::Content::ContentNamespace>
{
  /// @brief Hashes the canonical namespace text.
  std::size_t operator()(const CT::Content::ContentNamespace& value) const noexcept;
};

/// @brief Hash specialization for validated content families.
template <>
struct hash<CT::Content::ContentFamily>
{
  /// @brief Hashes the canonical family text.
  std::size_t operator()(const CT::Content::ContentFamily& value) const noexcept;
};

/// @brief Hash specialization for validated local names.
template <>
struct hash<CT::Content::ContentLocalName>
{
  /// @brief Hashes the canonical local name text.
  std::size_t operator()(const CT::Content::ContentLocalName& value) const noexcept;
};

/// @brief Hash specialization for semantic content identities.
template <>
struct hash<CT::Content::ContentID>
{
  /// @brief Hashes the canonical identity text.
  std::size_t operator()(const CT::Content::ContentID& value) const noexcept;
};

/// @brief Hash specialization for package identifiers.
template <>
struct hash<CT::Content::PackageID>
{
  /// @brief Hashes the canonical package identifier.
  std::size_t operator()(const CT::Content::PackageID& value) const noexcept;
};

/// @brief Hash specialization for contributor identifiers.
template <>
struct hash<CT::Content::ContributorID>
{
  /// @brief Hashes the canonical contributor identifier.
  std::size_t operator()(const CT::Content::ContributorID& value) const noexcept;
};

/// @brief Hash specialization for package versions.
template <>
struct hash<CT::Content::PackageVersion>
{
  /// @brief Hashes the canonical version text.
  std::size_t operator()(const CT::Content::PackageVersion& value) const noexcept;
};

} // namespace std
