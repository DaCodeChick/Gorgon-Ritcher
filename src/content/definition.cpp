#include "content_text.hpp"

#include <ct/content/definition.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

namespace CT::Content
{

namespace
{

Core::Status ValidateReferenceShape(const ContentReference& reference, const ContentLimits& limits)
{
  if (!Detail::ReferenceFamilyShapeValid(reference, limits))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Content reference has an invalid expected family");
  }
  if (!Detail::ReferenceTargetShapeValid(reference, limits))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Content reference has an invalid target identity");
  }
  return Core::Status::Ok();
}

} // namespace

const ContentID& DefinitionID(const SyntheticDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentID& { return value.id; }, definition);
}

const ContentID& DefinitionID(const ContentDefinition& definition) noexcept
{
  return std::visit([](const auto& value) -> const ContentID& { return value.id; }, definition);
}

std::string_view SyntheticFamilyName(const SyntheticDefinition& definition) noexcept
{
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
    return SyntheticTraitFamily;
  return SyntheticOptionFamily;
}

std::string_view DefinitionFamilyName(const ContentDefinition& definition) noexcept
{
  return std::visit(
    [](const auto& value) -> std::string_view
    {
      using Type = std::remove_cvref_t<decltype(value)>;
      if constexpr (std::is_same_v<Type, SyntheticTraitDefinition>)
        return SyntheticTraitFamily;
      else if constexpr (std::is_same_v<Type, SyntheticOptionDefinition>)
        return SyntheticOptionFamily;
      else if constexpr (std::is_same_v<Type, CampaignDefinition>)
        return CampaignDefinitionFamily;
      else if constexpr (std::is_same_v<Type, CampaignBootstrapDefinition>)
        return CampaignBootstrapFamily;
      else if constexpr (std::is_same_v<Type, CampaignCounterDefinition>)
        return CampaignCounterFamily;
      else if constexpr (std::is_same_v<Type, CampaignFlagDefinition>)
        return CampaignFlagFamily;
      else if constexpr (std::is_same_v<Type, CampaignStageDefinition>)
        return CampaignStageFamily;
      else if constexpr (std::is_same_v<Type, CampaignOutcomeDefinition>)
        return CampaignOutcomeFamily;
      else if constexpr (std::is_same_v<Type, ScriptDefinition>)
        return ScriptDefinitionFamily;
      else if constexpr (std::is_same_v<Type, EventDefinition>)
        return EventDefinitionFamily;
      else if constexpr (std::is_same_v<Type, FieldWorldDefinition>)
        return FieldWorldFamily;
      else if constexpr (std::is_same_v<Type, PresentationVisualDefinition>)
        return PresentationVisualFamily;
      else if constexpr (std::is_same_v<Type, PresentationAnimationDefinition>)
        return PresentationAnimationFamily;
      else if constexpr (std::is_same_v<Type, PresentationSceneDefinition>)
        return PresentationSceneFamily;
      else if constexpr (std::is_same_v<Type, PresentationFontDefinition>)
        return PresentationFontFamily;
      else if constexpr (std::is_same_v<Type, PresentationTextDefinition>)
        return PresentationTextFamily;
      else if constexpr (std::is_same_v<Type, PresentationUIDefinition>)
        return PresentationUIFamily;
      else if constexpr (std::is_same_v<Type, PresentationAudioDefinition>)
        return PresentationAudioFamily;
      else if constexpr (std::is_same_v<Type, PresentationCueDefinition>)
        return PresentationCueFamily;
      else if constexpr (std::is_same_v<Type, PresentationShowDefinition>)
        return PresentationShowFamily;
      else
      {
        static_assert(std::is_same_v<Type, BattleProfileDefinition>);
        return BattleProfileFamily;
      }
    },
    definition);
}

Core::Status ValidateContentLabel(std::string_view label, const ContentLimits& limits)
{
  if (label.empty() || label.size() > limits.maxLabelLength || Detail::HasAsciiControl(label))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_label",
                               "Invalid content label '" + Detail::DiagnosticExcerpt(label) +
                                 "': expected non-empty text without ASCII control bytes, within " +
                                 std::to_string(limits.maxLabelLength) + " bytes");
  }
  return Core::Status::Ok();
}

Core::Status ValidateNewDefinition(const SyntheticDefinition& definition, const ContentLimits& limits)
{
  const ContentID& id = DefinitionID(definition);
  if (!id.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  }
  if (id.Family().Value() != SyntheticFamilyName(definition))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.definition_family_mismatch",
                               "Definition '" + id.Canonical() + "' declares family '" + id.Family().Value() +
                                 "' but its typed payload family is '" + std::string(SyntheticFamilyName(definition)) +
                                 "'");
  }
  if (std::holds_alternative<SyntheticTraitDefinition>(definition))
  {
    const auto& trait = std::get<SyntheticTraitDefinition>(definition);
    return ValidateContentLabel(trait.label, limits);
  }
  const auto& option = std::get<SyntheticOptionDefinition>(definition);
  const Core::Status labelStatus = ValidateContentLabel(option.label, limits);
  if (!labelStatus)
    return labelStatus;
  if (option.trait.has_value())
  {
    const Core::Status referenceStatus = ValidateReferenceShape(*option.trait, limits);
    if (!referenceStatus)
      return referenceStatus;
  }
  return Core::Status::Ok();
}

Core::Status ValidateNewDefinition(const ContentDefinition& definition, const ContentLimits& limits)
{
  return std::visit(
    [&](const auto& value) -> Core::Status
    {
      using Type = std::remove_cvref_t<decltype(value)>;
      if constexpr (std::is_same_v<Type, SyntheticTraitDefinition> || std::is_same_v<Type, SyntheticOptionDefinition>)
        return ValidateNewDefinition(SyntheticDefinition{value}, limits);
      else if constexpr (std::is_same_v<Type, CampaignDefinition> ||
                         std::is_same_v<Type, CampaignBootstrapDefinition> ||
                         std::is_same_v<Type, CampaignCounterDefinition> ||
                         std::is_same_v<Type, CampaignFlagDefinition> ||
                         std::is_same_v<Type, CampaignStageDefinition> ||
                         std::is_same_v<Type, CampaignOutcomeDefinition>)
        return ValidateNewCampaignDefinition(value, limits);
      else if constexpr (std::is_same_v<Type, ScriptDefinition>)
        return ValidateNewScriptDefinition(value, limits);
      else if constexpr (std::is_same_v<Type, EventDefinition>)
        return ValidateNewEventDefinition(value, limits);
      else if constexpr (std::is_same_v<Type, FieldWorldDefinition>)
        return ValidateNewFieldWorldDefinition(value, limits);
      else if constexpr (std::is_same_v<Type, BattleProfileDefinition>)
        return ValidateBattleProfile(value, limits);
      else
        return ValidateNewPresentationDefinition(value, limits);
    },
    definition);
}

} // namespace CT::Content
