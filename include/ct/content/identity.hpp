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
namespace ct::content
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
  std::size_t max_namespace_length{128};
  /// Maximum canonical byte length of a dot-separated content family.
  std::size_t max_family_length{64};
  /// Maximum canonical byte length of a local content name.
  std::size_t max_local_name_length{128};
  /// Maximum canonical byte length of a package identifier.
  std::size_t max_package_id_length{64};
  /// Maximum canonical byte length of a contributor identifier.
  std::size_t max_contributor_id_length{64};
  /// Maximum byte length of a version string or version constraint.
  std::size_t max_version_length{64};
  /// Maximum byte length of a definition label.
  std::size_t max_label_length{128};
  /// Maximum byte length of a content description.
  std::size_t max_description_length{512};
  /// Maximum byte length of a campaign input command token.
  std::size_t max_input_name_length{32};
  /// Maximum byte length of a source-origin kind token.
  std::size_t max_origin_kind_length{32};
  /// Maximum byte length of a source-origin relative locator.
  std::size_t max_origin_locator_length{256};
  /// Maximum byte length of a resolution profile name.
  std::size_t max_profile_name_length{128};
  /// Maximum number of selected packages in one resolution.
  std::size_t max_packages{1024};
  /// Maximum number of namespaces owned by one package.
  std::size_t max_namespaces_per_package{64};
  /// Maximum number of definitions declared by one package.
  std::size_t max_definitions_per_package{1024};
  /// Maximum number of dependencies declared by one package.
  std::size_t max_dependencies_per_package{128};
  /// Maximum number of composition operations declared by one package.
  std::size_t max_operations_per_package{1024};
  /// Maximum number of base definitions across selected packages.
  std::size_t max_total_definitions{4096};
  /// Maximum number of content references across selected packages.
  std::size_t max_total_references{16384};
  /// Maximum composition history entries retained per base content identity.
  std::size_t max_history_entries_per_definition{64};
  /// Maximum root packages declared by one campaign definition.
  std::size_t max_campaign_root_packages{128};
  /// Maximum initial-state entries in one campaign bootstrap definition.
  std::size_t max_bootstrap_entries{128};
  /// Maximum transitions declared by one campaign stage.
  std::size_t max_transitions_per_stage{64};
  /// Maximum conditions in one campaign transition.
  std::size_t max_conditions_per_transition{32};
  /// Maximum effects in one campaign transition.
  std::size_t max_effects_per_transition{32};
  /// Maximum byte length of a normalized relative script source path.
  std::size_t max_script_source_path_length{256};
  /// Maximum byte length of a script entry function path.
  std::size_t max_script_entry_length{128};
  /// Maximum byte length of one capability token.
  std::size_t max_capability_token_length{64};
  /// Maximum requested capability declarations per script.
  std::size_t max_script_capabilities{16};
  /// Maximum byte length of an event trigger token.
  std::size_t max_event_trigger_length{64};
  /// Maximum number of map definitions in one field world.
  std::size_t max_field_maps{32};
  /// Maximum number of place definitions in one field world.
  std::size_t max_field_places{64};
  /// Maximum number of actor and object definitions in one field world.
  std::size_t max_field_entities{256};
  /// Maximum width of one field map in cells.
  std::size_t max_field_width{128};
  /// Maximum height of one field map in cells.
  std::size_t max_field_height{128};
  /// Maximum cells in one field map.
  std::size_t max_field_cells{8192};
  /// Maximum capability requirements declared by one presentation definition.
  std::size_t max_presentation_requirements{16};
  /// Maximum palette entries in one indexed visual resource.
  std::size_t max_presentation_palette{64};
  /// Maximum byte length of one presentation text value.
  std::size_t max_presentation_text_length{1024};
  /// Maximum frames declared by one presentation animation.
  std::size_t max_presentation_animation_frames{64};
  /// Maximum layers declared by one presentation scene.
  std::size_t max_presentation_scene_layers{64};
  /// Maximum glyph coverage ranges declared by one presentation font.
  std::size_t max_presentation_glyph_ranges{64};
  /// Maximum additional localized entries declared by one presentation text.
  std::size_t max_presentation_text_entries{64};
  /// Maximum elements declared by one presentation UI layout.
  std::size_t max_presentation_ui_elements{128};
  /// Maximum steps declared by one sequence-capable presentation audio resource.
  std::size_t max_presentation_audio_steps{256};
  /// Maximum entries declared by one presentation audio cue timeline.
  std::size_t max_presentation_cue_entries{128};
  /// Maximum text references declared by one presentation show binding.
  std::size_t max_presentation_show_texts{64};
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
  [[nodiscard]] constexpr bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical namespace text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& value() const noexcept { return value_; }

  friend auto operator<=>(const ContentNamespace&, const ContentNamespace&) = default;

private:
  explicit ContentNamespace(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend core::Status parse_content_namespace(std::string_view, ContentNamespace&, const ContentLimits&);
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
  [[nodiscard]] constexpr bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical family text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& value() const noexcept { return value_; }

  friend auto operator<=>(const ContentFamily&, const ContentFamily&) = default;

private:
  explicit ContentFamily(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend core::Status parse_content_family(std::string_view, ContentFamily&, const ContentLimits&);
  friend class ContentId;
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
  [[nodiscard]] constexpr bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical local name text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& value() const noexcept { return value_; }

  friend auto operator<=>(const ContentLocalName&, const ContentLocalName&) = default;

private:
  explicit ContentLocalName(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend core::Status parse_content_local_name(std::string_view, ContentLocalName&, const ContentLimits&);
  friend class ContentId;
};

/// @brief Typed, scoped semantic content identity.
///
/// Canonical text is `<namespace>:<family>/<local-name>`, for example
/// `starlight.schema:synthetic.trait/ember`. The triple is the semantic identity; it
/// carries no storage offset, numeric resource slot, runtime entity handle or provenance
/// metadata. Two ids are equal only when their canonical namespace, family and local
/// name are equal. Invariant: a valid id has non-empty canonical text; default
/// construction yields an invalid id with empty canonical text.
class ContentId final
{
public:
  /// @brief Constructs an invalid empty identity.
  ContentId() = default;

  /// @brief Parses canonical semantic identity text.
  /// @param text Text in `<namespace>:<family>/<local-name>` form.
  /// @param out Receives the parsed identity only on success; unchanged on error.
  /// @param limits Length limits used for each component.
  /// @return Status::ok(); validation/`content.invalid_identity` for malformed
  /// delimiter structure, or the component diagnostic for an invalid component.
  [[nodiscard]] static core::Status parse(std::string_view text, ContentId& out, const ContentLimits& limits = {});

  /// @brief Reports whether this identity was successfully parsed.
  [[nodiscard]] constexpr bool valid() const noexcept { return !canonical_.empty(); }
  /// @brief Returns the owning namespace component.
  [[nodiscard]] constexpr const ContentNamespace& namespace_name() const noexcept { return namespace_; }
  /// @brief Returns the content family component.
  [[nodiscard]] constexpr const ContentFamily& family() const noexcept { return family_; }
  /// @brief Returns the local name component.
  [[nodiscard]] constexpr const ContentLocalName& local_name() const noexcept { return local_name_; }
  /// @brief Returns the canonical `<namespace>:<family>/<local-name>` text.
  [[nodiscard]] constexpr const std::string& canonical() const noexcept { return canonical_; }

  friend auto operator<=>(const ContentId&, const ContentId&) = default;

private:
  ContentId(ContentNamespace namespace_value, ContentFamily family_value, ContentLocalName local_value,
            std::string canonical_value)
      : namespace_(std::move(namespace_value))
      , family_(std::move(family_value))
      , local_name_(std::move(local_value))
      , canonical_(std::move(canonical_value))
  {
  }

  ContentNamespace namespace_{};
  ContentFamily family_{};
  ContentLocalName local_name_{};
  std::string canonical_{};
};

/// @brief Parses a namespace string into a validated namespace value.
/// @param text Candidate namespace; must be non-empty dot-separated lowercase tokens.
/// @param out Receives the namespace only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_namespace` on malformed text.
[[nodiscard]] core::Status parse_content_namespace(std::string_view text, ContentNamespace& out,
                                                   const ContentLimits& limits = {});

/// @brief Parses a content family string into a validated family value.
/// @param text Candidate family; must be non-empty dot-separated lowercase tokens.
/// @param out Receives the family only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_family` on malformed text.
[[nodiscard]] core::Status parse_content_family(std::string_view text, ContentFamily& out,
                                                const ContentLimits& limits = {});

/// @brief Reports whether text is a valid lowercase local content token.
/// @param text Candidate token.
/// @param limits Structural limits; uses `max_local_name_length`.
/// @return True for a non-empty lowercase-letter-prefixed token of lowercase letters,
/// digits and underscores within the configured length.
[[nodiscard]] constexpr bool is_valid_local_token(std::string_view text, const ContentLimits& limits = {}) noexcept
{
  if (text.empty() || text.size() > limits.max_local_name_length || !core::is_ascii_lower(text.front()))
    return false;
  for (std::size_t index = 1; index < text.size(); ++index)
  {
    const char character = text[index];
    if (!(core::is_ascii_lower(character) || core::is_ascii_digit(character) || character == '_'))
      return false;
  }
  return true;
}

/// @brief Parses a local content name into a validated value.
/// @param text Candidate local name; must be a single lowercase token.
/// @param out Receives the local name only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_local_name` on malformed text.
[[nodiscard]] core::Status parse_content_local_name(std::string_view text, ContentLocalName& out,
                                                    const ContentLimits& limits = {});

/// @brief Validated logical package identifier (single lowercase token).
class PackageId final
{
public:
  /// @brief Constructs an invalid empty package identifier.
  PackageId() = default;

  /// @brief Reports whether this identifier passed parsing.
  [[nodiscard]] constexpr bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical identifier text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& value() const noexcept { return value_; }

  friend auto operator<=>(const PackageId&, const PackageId&) = default;

private:
  explicit PackageId(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend core::Status parse_package_id(std::string_view, PackageId&, const ContentLimits&);
};

/// @brief Parses a logical package identifier.
/// @param text Single lowercase ASCII token.
/// @param out Receives the identifier only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_package_id` on malformed text.
[[nodiscard]] core::Status parse_package_id(std::string_view text, PackageId& out, const ContentLimits& limits = {});

/// @brief Validated contributor identifier (single lowercase token).
class ContributorId final
{
public:
  /// @brief Constructs an invalid empty contributor identifier.
  ContributorId() = default;

  /// @brief Reports whether this identifier passed parsing.
  [[nodiscard]] constexpr bool valid() const noexcept { return !value_.empty(); }
  /// @brief Returns the canonical identifier text, or empty for an invalid value.
  [[nodiscard]] constexpr const std::string& value() const noexcept { return value_; }

  friend auto operator<=>(const ContributorId&, const ContributorId&) = default;

private:
  explicit ContributorId(std::string value) : value_(std::move(value)) {}

  std::string value_{};

  friend core::Status parse_contributor_id(std::string_view, ContributorId&, const ContentLimits&);
};

/// @brief Parses a contributor identifier.
/// @param text Single lowercase ASCII token.
/// @param out Receives the identifier only on success; unchanged on error.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_contributor` on malformed text.
[[nodiscard]] core::Status parse_contributor_id(std::string_view text, ContributorId& out,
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
  /// @return Status::ok(); validation/`content.invalid_version` for malformed or
  /// overflowing components.
  [[nodiscard]] static core::Status parse(std::string_view text, PackageVersion& out, const ContentLimits& limits = {});

  /// @brief Reports whether this version was parsed successfully.
  [[nodiscard]] constexpr bool valid() const noexcept { return valid_; }
  /// @brief Returns the major component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t major() const noexcept { return major_; }
  /// @brief Returns the minor component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t minor() const noexcept { return minor_; }
  /// @brief Returns the patch component (zero for an invalid version).
  [[nodiscard]] constexpr std::uint64_t patch() const noexcept { return patch_; }
  /// @brief Returns canonical `major.minor.patch` text, or empty if invalid.
  [[nodiscard]] constexpr const std::string& canonical() const noexcept { return canonical_; }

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
  any,
  /// Matches candidate versions equal to the bound.
  equal,
  /// Matches candidate versions strictly greater than the bound.
  greater,
  /// Matches candidate versions greater than or equal to the bound.
  greater_equal,
  /// Matches candidate versions strictly less than the bound.
  less,
  /// Matches candidate versions less than or equal to the bound.
  less_equal,
};

/// @brief Returns the canonical operator spelling (`any`, `=`, `>`, `>=`, `<`, `<=`).
[[nodiscard]] const char* to_string(VersionOperator op) noexcept;

/// @brief Single-clause version constraint (`any` or one comparison).
///
/// Grammar: `any`, a bare `major.minor.patch` (equivalent to `=version`), or one of the
/// operators `=`, `>`, `>=`, `<`, `<=` immediately followed by a version. Multiple
/// clauses and whitespace are rejected rather than interpreted heuristically.
struct VersionConstraint final
{
  /// Comparison operator; `any` ignores `version`.
  VersionOperator op{VersionOperator::any};
  /// Bound version; valid for every operator except `any`.
  PackageVersion version{};

  /// @brief Reports whether a candidate version satisfies this constraint.
  /// @param candidate Candidate version; an invalid candidate never matches.
  /// @return True when `candidate` is valid and satisfies the operator.
  [[nodiscard]] bool matches(const PackageVersion& candidate) const noexcept;

  /// @brief Returns canonical constraint text.
  [[nodiscard]] std::string canonical() const;

  friend bool operator==(const VersionConstraint&, const VersionConstraint&) = default;
};

/// @brief Parses one version constraint.
/// @param text Constraint grammar text.
/// @param out Receives the constraint only on success; unchanged on error.
/// @param limits Version-length limit.
/// @return Status::ok(); validation/`content.invalid_version_constraint` for any malformed
/// constraint grammar or invalid bound version.
[[nodiscard]] core::Status parse_version_constraint(std::string_view text, VersionConstraint& out,
                                                    const ContentLimits& limits = {});

/// @brief Typed reference to a content identity with an expected content family.
///
/// `expected_family` is the referencing schema's declared target family (for synthetic
/// options this is `synthetic.trait`). Resolution rejects references whose expected
/// family does not match the target identity family, whose target does not exist or is
/// not visible, or whose target is disabled or removed. Identity and field types prevent
/// confusion between a content identity and other identity categories.
struct ContentReference final
{
  /// Family expected by the referencing schema.
  ContentFamily expected_family{};
  /// Target semantic content identity.
  ContentId target{};

  /// @brief Reports whether both reference fields have valid syntactic shape.
  /// @note Does not prove that the target exists, is visible or matches the family;
  /// those semantic checks belong to content resolution.
  [[nodiscard]] constexpr bool structurally_valid() const noexcept { return expected_family.valid() && target.valid(); }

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
/// @return Status::ok(); validation/`content.invalid_origin` when `kind` is empty or
/// malformed, or when `locator` is non-empty and is not a safe relative forward-slash
/// path (absolute paths, backslashes, drive-like colons, `.`/`..` segments, empty
/// segments, control characters and disallowed bytes are rejected).
[[nodiscard]] core::Status validate_source_origin(const SourceOrigin& origin, const ContentLimits& limits = {});

} // namespace ct::content

namespace std
{

/// @brief Hash specialization for validated namespaces.
template <>
struct hash<ct::content::ContentNamespace>
{
  /// @brief Hashes the canonical namespace text.
  std::size_t operator()(const ct::content::ContentNamespace& value) const noexcept;
};

/// @brief Hash specialization for validated content families.
template <>
struct hash<ct::content::ContentFamily>
{
  /// @brief Hashes the canonical family text.
  std::size_t operator()(const ct::content::ContentFamily& value) const noexcept;
};

/// @brief Hash specialization for validated local names.
template <>
struct hash<ct::content::ContentLocalName>
{
  /// @brief Hashes the canonical local name text.
  std::size_t operator()(const ct::content::ContentLocalName& value) const noexcept;
};

/// @brief Hash specialization for semantic content identities.
template <>
struct hash<ct::content::ContentId>
{
  /// @brief Hashes the canonical identity text.
  std::size_t operator()(const ct::content::ContentId& value) const noexcept;
};

/// @brief Hash specialization for package identifiers.
template <>
struct hash<ct::content::PackageId>
{
  /// @brief Hashes the canonical package identifier.
  std::size_t operator()(const ct::content::PackageId& value) const noexcept;
};

/// @brief Hash specialization for contributor identifiers.
template <>
struct hash<ct::content::ContributorId>
{
  /// @brief Hashes the canonical contributor identifier.
  std::size_t operator()(const ct::content::ContributorId& value) const noexcept;
};

/// @brief Hash specialization for package versions.
template <>
struct hash<ct::content::PackageVersion>
{
  /// @brief Hashes the canonical version text.
  std::size_t operator()(const ct::content::PackageVersion& value) const noexcept;
};

} // namespace std
