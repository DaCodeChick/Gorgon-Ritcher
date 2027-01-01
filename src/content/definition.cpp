#include "content_text.hpp"

#include <ct/content/definition.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

namespace ct::content
{

namespace
{

core::Status validate_reference_shape(const ContentReference& reference, const ContentLimits& limits)
{
  if (!detail::reference_family_shape_valid(reference, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid expected family");
  }
  if (!detail::reference_target_shape_valid(reference, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Content reference has an invalid target identity");
  }
  return core::Status::ok();
}

} // namespace

const ContentId& definition_id(const SyntheticDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentId& { return value.id; }, definition);
}

const ContentId& definition_id(const ContentDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentId& { return value.id; }, definition);
}

std::string_view synthetic_family_name(const SyntheticDefinition& definition) noexcept
{
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
    return kSyntheticTraitFamily;
  return kSyntheticOptionFamily;
}

std::string_view definition_family_name(const ContentDefinition& definition) noexcept
{
  return std::visit(
    [](const auto& value) -> std::string_view
    {
      using Type = std::remove_cvref_t<decltype(value)>;
      if constexpr (std::is_same_v<Type, SyntheticTraitDefinition>)
        return kSyntheticTraitFamily;
      else if constexpr (std::is_same_v<Type, SyntheticOptionDefinition>)
        return kSyntheticOptionFamily;
      else if constexpr (std::is_same_v<Type, CampaignDefinition>)
        return kCampaignDefinitionFamily;
      else if constexpr (std::is_same_v<Type, CampaignBootstrapDefinition>)
        return kCampaignBootstrapFamily;
      else if constexpr (std::is_same_v<Type, CampaignCounterDefinition>)
        return kCampaignCounterFamily;
      else if constexpr (std::is_same_v<Type, CampaignFlagDefinition>)
        return kCampaignFlagFamily;
      else if constexpr (std::is_same_v<Type, CampaignStageDefinition>)
        return kCampaignStageFamily;
      else if constexpr (std::is_same_v<Type, CampaignOutcomeDefinition>)
        return kCampaignOutcomeFamily;
      else if constexpr (std::is_same_v<Type, ScriptDefinition>)
        return kScriptDefinitionFamily;
      else if constexpr (std::is_same_v<Type, EventDefinition>)
        return kEventDefinitionFamily;
      else if constexpr (std::is_same_v<Type, FieldWorldDefinition>)
        return kFieldWorldFamily;
      else if constexpr (std::is_same_v<Type, PresentationVisualDefinition>)
        return kPresentationVisualFamily;
      else if constexpr (std::is_same_v<Type, PresentationAnimationDefinition>)
        return kPresentationAnimationFamily;
      else if constexpr (std::is_same_v<Type, PresentationSceneDefinition>)
        return kPresentationSceneFamily;
      else if constexpr (std::is_same_v<Type, PresentationFontDefinition>)
        return kPresentationFontFamily;
      else if constexpr (std::is_same_v<Type, PresentationTextDefinition>)
        return kPresentationTextFamily;
      else if constexpr (std::is_same_v<Type, PresentationUiDefinition>)
        return kPresentationUiFamily;
      else if constexpr (std::is_same_v<Type, PresentationAudioDefinition>)
        return kPresentationAudioFamily;
      else if constexpr (std::is_same_v<Type, PresentationCueDefinition>)
        return kPresentationCueFamily;
      else if constexpr (std::is_same_v<Type, PresentationShowDefinition>)
        return kPresentationShowFamily;
      else
      {
        static_assert(std::is_same_v<Type, BattleProfileDefinition>);
        return kBattleProfileFamily;
      }
    },
    definition);
}

core::Status validate_content_label(std::string_view label, const ContentLimits& limits)
{
  if (label.empty() || label.size() > limits.max_label_length || detail::has_ascii_control(label))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_label",
                               "Invalid content label '" + detail::diagnostic_excerpt(label) +
                                 "': expected non-empty text without ASCII control bytes, within " +
                                 std::to_string(limits.max_label_length) + " bytes");
  }
  return core::Status::ok();
}

core::Status validate_new_definition(const SyntheticDefinition& definition, const ContentLimits& limits)
{
  const ContentId& id = definition_id(definition);
  if (!id.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  }
  if (id.family().value() != synthetic_family_name(definition))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' declares family '" + id.family().value() +
                                 "' but its typed payload family is '" +
                                 std::string(synthetic_family_name(definition)) + "'");
  }
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
  {
    const auto& trait = std::get<SyntheticTraitDefinition>(definition);
    return validate_content_label(trait.label, limits);
  }
  const auto& option = std::get<SyntheticOptionDefinition>(definition);
  const core::Status label_status = validate_content_label(option.label, limits);
  if (!label_status)
    return label_status;
  if (option.trait.has_value())
  {
    const core::Status reference_status = validate_reference_shape(*option.trait, limits);
    if (!reference_status)
      return reference_status;
  }
  return core::Status::ok();
}

core::Status validate_new_definition(const ContentDefinition& definition, const ContentLimits& limits)
{
  return std::visit(
    [&](const auto& value) -> core::Status
    {
      using Type = std::remove_cvref_t<decltype(value)>;
      if constexpr (std::is_same_v<Type, SyntheticTraitDefinition> || std::is_same_v<Type, SyntheticOptionDefinition>)
        return validate_new_definition(SyntheticDefinition{value}, limits);
      else if constexpr (std::is_same_v<Type, CampaignDefinition> ||
                         std::is_same_v<Type, CampaignBootstrapDefinition> ||
                         std::is_same_v<Type, CampaignCounterDefinition> ||
                         std::is_same_v<Type, CampaignFlagDefinition> ||
                         std::is_same_v<Type, CampaignStageDefinition> ||
                         std::is_same_v<Type, CampaignOutcomeDefinition>)
        return validate_new_campaign_definition(value, limits);
      else if constexpr (std::is_same_v<Type, ScriptDefinition>)
        return validate_new_script_definition(value, limits);
      else if constexpr (std::is_same_v<Type, EventDefinition>)
        return validate_new_event_definition(value, limits);
      else if constexpr (std::is_same_v<Type, FieldWorldDefinition>)
        return validate_new_field_world_definition(value, limits);
      else if constexpr (std::is_same_v<Type, BattleProfileDefinition>)
        return validate_battle_profile(value, limits);
      else
        return validate_new_presentation_definition(value, limits);
    },
    definition);
}

} // namespace ct::content
