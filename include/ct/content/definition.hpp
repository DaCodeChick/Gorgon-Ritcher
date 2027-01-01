#pragma once

#include <ct/content/battle_definition.hpp>
#include <ct/content/campaign_definition.hpp>
#include <ct/content/field_definition.hpp>
#include <ct/content/identity.hpp>
#include <ct/content/presentation_definition.hpp>
#include <ct/content/script_definition.hpp>
#include <ct/core/status.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

/// @brief Typed synthetic and campaign content definitions used by content resolution and
/// composition.
namespace ct::content
{

/// @brief Canonical family name for the synthetic trait definition family.
///
/// Synthetic families are bounded schemas for exercising reference resolution and
/// composition, not production gameplay content families. Family-specific native schemas
/// are outside this interface and do not inherit these shapes.
inline constexpr std::string_view kSyntheticTraitFamily = "synthetic.trait";

/// @brief Canonical family name for the synthetic option definition family.
inline constexpr std::string_view kSyntheticOptionFamily = "synthetic.option";

/// @brief Synthetic trait definition carrying a label and signed magnitude.
///
/// The `id` must use family `synthetic.trait`. Values are validated structurally by
/// package validation; identity, definition and provenance remain separate.
struct SyntheticTraitDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Signed synthetic magnitude; no platform-derived width or capacity limit applies.
  std::int64_t magnitude{0};

  friend bool operator==(const SyntheticTraitDefinition&, const SyntheticTraitDefinition&) = default;
};

/// @brief Synthetic option definition carrying fields and an optional typed trait reference.
///
/// The `id` must use family `synthetic.option`. When `trait` is present, the referenced
/// target must resolve to an active `synthetic.trait` definition visible to the authoring
/// package.
struct SyntheticOptionDefinition final
{
  /// Semantic identity of this definition.
  ContentId id{};
  /// Non-empty bounded display label.
  std::string label{};
  /// Signed synthetic option value; no platform-derived width or capacity limit applies.
  std::int64_t value{0};
  /// Optional typed reference to a synthetic trait definition.
  std::optional<ContentReference> trait{};

  friend bool operator==(const SyntheticOptionDefinition&, const SyntheticOptionDefinition&) = default;
};

/// @brief Closed typed variant of the synthetic verification definitions.
///
/// This finite variant exists to exercise the reusable identity, reference, resolution and
/// composition machinery with bounded synthetic fixtures. It is not a universal property
/// dictionary or a production schema.
using SyntheticDefinition = std::variant<SyntheticTraitDefinition, SyntheticOptionDefinition>;

/// @brief Closed typed variant of all content definitions supported by the unified model.
///
/// Every family is an explicitly typed schema with its own validation rules, references,
/// composition payloads and canonical serialization. The variant is extended only when a
/// new family is intentionally added; it is not an untyped property dictionary.
using ContentDefinition =
  std::variant<SyntheticTraitDefinition, SyntheticOptionDefinition, CampaignDefinition, CampaignBootstrapDefinition,
               CampaignCounterDefinition, CampaignFlagDefinition, CampaignStageDefinition, CampaignOutcomeDefinition,
               ScriptDefinition, EventDefinition, FieldWorldDefinition, PresentationVisualDefinition,
               PresentationAnimationDefinition, PresentationSceneDefinition, PresentationFontDefinition,
               PresentationTextDefinition, PresentationUiDefinition, PresentationAudioDefinition,
               PresentationCueDefinition, PresentationShowDefinition, BattleProfileDefinition>;

/// @brief Returns the semantic identity of a synthetic definition.
/// @param definition Definition to inspect.
/// @return Reference owned by the caller's definition value.
[[nodiscard]] const ContentId& definition_id(const SyntheticDefinition& definition) noexcept;

/// @brief Returns the semantic identity of a content definition.
/// @param definition Definition to inspect.
/// @return Reference owned by the caller's definition value.
[[nodiscard]] const ContentId& definition_id(const ContentDefinition& definition) noexcept;

/// @brief Returns the canonical family name required by a synthetic definition variant.
/// @param definition Definition to inspect.
/// @return `synthetic.trait` or `synthetic.option`.
[[nodiscard]] std::string_view synthetic_family_name(const SyntheticDefinition& definition) noexcept;

/// @brief Returns the canonical family name required by a content definition variant.
/// @param definition Definition to inspect.
/// @return Family name such as `synthetic.trait`, `campaign.stage` or `campaign.outcome`.
[[nodiscard]] std::string_view definition_family_name(const ContentDefinition& definition) noexcept;

/// @brief Validates a definition label.
/// @param label Candidate label; must be non-empty, at most `max_label_length` bytes and
/// contain no ASCII control bytes.
/// @param limits Length limits.
/// @return Status::ok(); validation/`content.invalid_label` for an invalid label.
[[nodiscard]] core::Status validate_content_label(std::string_view label, const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new synthetic definition.
/// @param definition Definition to validate.
/// @param limits Structural limits.
/// @return Status::ok(); validation/`content.definition_family_mismatch` when the
/// identity family does not match the definition variant, or a label/reference
/// validation status. Semantic reference existence and visibility are checked during
/// resolution, not here.
[[nodiscard]] core::Status validate_new_definition(const SyntheticDefinition& definition,
                                                   const ContentLimits& limits = {});

/// @brief Validates the structural shape of a brand new typed content definition.
/// @param definition Definition to validate.
/// @param limits Structural limits.
/// @return Status::ok(); validation/`content.definition_family_mismatch` when the
/// identity family does not match the definition variant, or a payload validation status.
/// Semantic reference existence, visibility and cross-definition state rules are checked
/// during resolution, not here.
[[nodiscard]] core::Status validate_new_definition(const ContentDefinition& definition,
                                                   const ContentLimits& limits = {});

} // namespace ct::content
