#pragma once

#include <ct/content/definition.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/// @brief Explicit typed composition operations for synthetic content.
namespace ct::content
{

/// @brief Full replacement payload for a synthetic trait definition.
///
/// The operation target identity and family are unchanged; replacement supplies only the
/// typed payload fields. A replacement variant whose family differs from the target
/// definition is rejected, never coerced.
struct SyntheticTraitReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement magnitude.
  std::int64_t magnitude{0};

  friend bool operator==(const SyntheticTraitReplacement&, const SyntheticTraitReplacement&) = default;
};

/// @brief Full replacement payload for a synthetic option definition.
struct SyntheticOptionReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement value.
  std::int64_t value{0};
  /// Replacement optional trait reference.
  std::optional<ContentReference> trait{};

  friend bool operator==(const SyntheticOptionReplacement&, const SyntheticOptionReplacement&) = default;
};

/// @brief Explicit partial overlay for a synthetic trait definition.
///
/// At least one field must be present. Fields that are absent keep the current resolved
/// value. Overlays are applied only in dependency-established order and never by package
/// enumeration order.
struct SyntheticTraitOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the magnitude.
  std::optional<std::int64_t> magnitude{};

  friend bool operator==(const SyntheticTraitOverlay&, const SyntheticTraitOverlay&) = default;
};

/// @brief Explicit partial overlay for a synthetic option definition.
///
/// At least one change must be present. The trait reference can be kept, replaced or
/// cleared explicitly; setting and clearing simultaneously is invalid.
struct SyntheticOptionOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the value.
  std::optional<std::int64_t> value{};
  /// When present, replaces the trait reference.
  std::optional<ContentReference> set_trait{};
  /// When true, clears the trait reference; cannot be combined with `set_trait`.
  bool clear_trait{false};

  friend bool operator==(const SyntheticOptionOverlay&, const SyntheticOptionOverlay&) = default;
};

/// @brief Full replacement payload for a campaign definition.
struct CampaignDefinitionReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement description.
  std::string description{};
  /// Replacement profile name.
  std::string profile_name{};
  /// Replacement root package identities.
  std::vector<PackageId> root_packages{};
  /// Replacement bootstrap reference.
  ContentReference bootstrap{};

  friend bool operator==(const CampaignDefinitionReplacement&, const CampaignDefinitionReplacement&) = default;
};

/// @brief Full replacement payload for a campaign bootstrap definition.
struct CampaignBootstrapReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement initial stage reference.
  ContentReference initial_stage{};
  /// Replacement optional field-world reference.
  std::optional<ContentReference> field_world{};
  /// Replacement optional presentation show reference.
  std::optional<ContentReference> presentation{};
  /// Replacement initial counter entries.
  std::vector<CampaignCounterInitial> initial_counters{};
  /// Replacement initial flag entries.
  std::vector<CampaignFlagInitial> initial_flags{};

  friend bool operator==(const CampaignBootstrapReplacement&, const CampaignBootstrapReplacement&) = default;
};

/// @brief Full replacement payload for a campaign counter definition.
struct CampaignCounterReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement inclusive minimum.
  std::int64_t minimum{0};
  /// Replacement inclusive maximum.
  std::int64_t maximum{0};
  /// Replacement default initial value.
  std::int64_t initial_value{0};

  friend bool operator==(const CampaignCounterReplacement&, const CampaignCounterReplacement&) = default;
};

/// @brief Full replacement payload for a campaign flag definition.
struct CampaignFlagReplacement final
{
  /// Replacement label.
  std::string label{};

  friend bool operator==(const CampaignFlagReplacement&, const CampaignFlagReplacement&) = default;
};

/// @brief Full replacement payload for a campaign stage definition.
struct CampaignStageReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement description.
  std::string description{};
  /// Replacement transitions.
  std::vector<CampaignTransition> transitions{};

  friend bool operator==(const CampaignStageReplacement&, const CampaignStageReplacement&) = default;
};

/// @brief Full replacement payload for a terminal campaign outcome definition.
struct CampaignOutcomeReplacement final
{
  /// Replacement label.
  std::string label{};
  /// Replacement description.
  std::string description{};
  /// Replacement success flag.
  bool success{true};

  friend bool operator==(const CampaignOutcomeReplacement&, const CampaignOutcomeReplacement&) = default;
};

/// @brief Explicit partial overlay for a campaign stage definition.
///
/// At least one field must be present. An absent transitions field keeps the current
/// transitions; a present transitions field replaces the whole transition list.
struct CampaignStageOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the description.
  std::optional<std::string> description{};
  /// When present, replaces all transitions.
  std::optional<std::vector<CampaignTransition>> transitions{};

  friend bool operator==(const CampaignStageOverlay&, const CampaignStageOverlay&) = default;
};

/// @brief Explicit partial overlay for a terminal campaign outcome definition.
///
/// At least one field must be present. Absent fields keep their current values.
struct CampaignOutcomeOverlay final
{
  /// When present, replaces the label.
  std::optional<std::string> label{};
  /// When present, replaces the description.
  std::optional<std::string> description{};
  /// When present, replaces the success flag.
  std::optional<bool> success{};

  friend bool operator==(const CampaignOutcomeOverlay&, const CampaignOutcomeOverlay&) = default;
};

/// @brief Explicit full replacement for a script definition payload.
struct ScriptDefinitionReplacement final
{
  /// Replacement display label.
  std::string label{};
  /// Replacement description.
  std::string description{};
  /// Replacement normalized relative source path.
  std::string source{};
  /// Replacement entry function path.
  std::string entry{};
  /// Replacement required host API version.
  std::uint32_t host_api_version{kScriptHostApiVersion};
  /// Replacement requested capability tokens.
  std::vector<std::string> requested_capabilities{};

  friend bool operator==(const ScriptDefinitionReplacement&, const ScriptDefinitionReplacement&) = default;
};

/// @brief Explicit full replacement for an event definition payload.
struct EventDefinitionReplacement final
{
  /// Replacement display label.
  std::string label{};
  /// Replacement description.
  std::string description{};
  /// Replacement trigger token.
  std::string trigger{};
  /// Replacement execution subject scope.
  EventContextKind context{EventContextKind::campaign};
  /// Replacement typed script reference.
  ContentReference script{};

  friend bool operator==(const EventDefinitionReplacement&, const EventDefinitionReplacement&) = default;
};

/// @brief Explicit full replacement for a field-world definition payload.
struct FieldWorldReplacement final
{
  /// Replacement world payload.
  FieldWorldDefinition world{};

  friend bool operator==(const FieldWorldReplacement&, const FieldWorldReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation visual definition payload.
struct PresentationVisualReplacement final
{
  /// Replacement visual payload.
  PresentationVisualDefinition visual{};

  friend bool operator==(const PresentationVisualReplacement&, const PresentationVisualReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation animation definition payload.
struct PresentationAnimationReplacement final
{
  /// Replacement animation payload.
  PresentationAnimationDefinition animation{};

  friend bool operator==(const PresentationAnimationReplacement&, const PresentationAnimationReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation scene definition payload.
struct PresentationSceneReplacement final
{
  /// Replacement scene payload.
  PresentationSceneDefinition scene{};

  friend bool operator==(const PresentationSceneReplacement&, const PresentationSceneReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation font definition payload.
struct PresentationFontReplacement final
{
  /// Replacement font payload.
  PresentationFontDefinition font{};

  friend bool operator==(const PresentationFontReplacement&, const PresentationFontReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation text definition payload.
struct PresentationTextReplacement final
{
  /// Replacement text payload.
  PresentationTextDefinition text{};

  friend bool operator==(const PresentationTextReplacement&, const PresentationTextReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation UI definition payload.
struct PresentationUiReplacement final
{
  /// Replacement UI payload.
  PresentationUiDefinition ui{};

  friend bool operator==(const PresentationUiReplacement&, const PresentationUiReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation audio definition payload.
struct PresentationAudioReplacement final
{
  /// Replacement audio payload.
  PresentationAudioDefinition audio{};

  friend bool operator==(const PresentationAudioReplacement&, const PresentationAudioReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation cue definition payload.
struct PresentationCueReplacement final
{
  /// Replacement cue payload.
  PresentationCueDefinition cue{};

  friend bool operator==(const PresentationCueReplacement&, const PresentationCueReplacement&) = default;
};

/// @brief Explicit full replacement for a presentation show definition payload.
struct PresentationShowReplacement final
{
  /// Replacement show payload.
  PresentationShowDefinition show{};

  friend bool operator==(const PresentationShowReplacement&, const PresentationShowReplacement&) = default;
};

/// @brief Explicit full replacement for a battle profile definition payload.
struct BattleProfileReplacement final
{
  /// Replacement profile payload; identity is preserved from the target.
  BattleProfileDefinition profile{};
  friend bool operator==(const BattleProfileReplacement&, const BattleProfileReplacement&) = default;
};

/// @brief Explicitly disables a visible target definition.
///
/// A disabled definition is absent from resolved content. References to it fail with
/// `content.reference_disabled`, and later composition operations targeting it are
/// refused.
struct DisableOperation final
{
  friend bool operator==(const DisableOperation&, const DisableOperation&) = default;
};

/// @brief Explicitly removes a visible target definition.
///
/// A removed definition is absent from resolved content. References to it fail with
/// `content.reference_removed`, and later composition operations targeting it are
/// refused.
struct RemoveOperation final
{
  friend bool operator==(const RemoveOperation&, const RemoveOperation&) = default;
};

/// @brief Discriminated sorted composition operation kinds used in provenance history.
enum class CompositionOperationKind : std::uint8_t
{
  /// Explicit full replacement.
  replace,
  /// Explicit typed partial overlay.
  overlay,
  /// Explicit disable.
  disable,
  /// Explicit remove.
  remove,
};

/// @brief Returns the canonical lowercase operation name.
/// @param kind Operation kind.
/// @return Static string such as `"replace"`.
[[nodiscard]] const char* to_string(CompositionOperationKind kind) noexcept;

/// @brief Typed composition action variant.
using CompositionAction =
  std::variant<SyntheticTraitReplacement, SyntheticOptionReplacement, SyntheticTraitOverlay, SyntheticOptionOverlay,
               CampaignDefinitionReplacement, CampaignBootstrapReplacement, CampaignCounterReplacement,
               CampaignFlagReplacement, CampaignStageReplacement, CampaignOutcomeReplacement,
               ScriptDefinitionReplacement, EventDefinitionReplacement, FieldWorldReplacement, CampaignStageOverlay,
               CampaignOutcomeOverlay, PresentationVisualReplacement, PresentationAnimationReplacement,
               PresentationSceneReplacement, PresentationFontReplacement, PresentationTextReplacement,
               PresentationUiReplacement, PresentationAudioReplacement, PresentationCueReplacement,
               PresentationShowReplacement, BattleProfileReplacement, DisableOperation, RemoveOperation>;

/// @brief One explicit composition operation from a package against a visible target.
///
/// `target` is the public semantic content identity and is never reinterpreted as a
/// runtime handle. At most one operation per target may appear in one package. Multiple
/// packages may modify the same target only when their packages are pairwise ordered by
/// explicit dependency reachability; independent overlapping modifications are rejected
/// as conflicts with contributor attribution.
struct ContentOperation final
{
  /// Visible base definition targeted by this operation.
  ContentId target{};
  /// Typed payload or availability action.
  CompositionAction action{};

  friend bool operator==(const ContentOperation&, const ContentOperation&) = default;
};

/// @brief Returns the operation kind represented by a composition action.
[[nodiscard]] CompositionOperationKind operation_kind(const CompositionAction& action) noexcept;

/// @brief Validates the structural shape of a composition operation.
/// @param operation Operation to validate.
/// @param limits Structural and reference limits.
/// @return Status::ok(); validation/`content.invalid_operation` for malformed payloads
/// (empty overlay, combined set/clear trait, invalid label), validation/
/// `content.invalid_reference` for a structurally invalid reference, or
/// validation/`content.invalid_identity` for an invalid target identity.
[[nodiscard]] core::Status validate_operation_shape(const ContentOperation& operation,
                                                    const ContentLimits& limits = {});

} // namespace ct::content
