#include <ct/content/composition.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace CT::Content
{

namespace
{

Core::Status ValidateReferenceFields(const std::optional<ContentReference>& reference, const ContentLimits& limits)
{
  if (!reference.has_value())
    return Core::Status::Ok();
  const ContentReference& value = *reference;
  if (!value.expectedFamily.Valid() || value.expectedFamily.Value().size() > limits.maxFamilyLength ||
      !value.target.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Composition operation contains a structurally invalid content reference");
  }
  return Core::Status::Ok();
}

} // namespace

const char* ToString(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::Replace:
      return "replace";
    case CompositionOperationKind::Overlay:
      return "overlay";
    case CompositionOperationKind::Disable:
      return "disable";
    case CompositionOperationKind::Remove:
      return "remove";
  }
  return "replace";
}

CompositionOperationKind OperationKind(const CompositionAction& action) noexcept
{
  if (std::holds_alternative<SyntheticTraitReplacement>(action) ||
      std::holds_alternative<SyntheticOptionReplacement>(action) ||
      std::holds_alternative<CampaignDefinitionReplacement>(action) ||
      std::holds_alternative<CampaignBootstrapReplacement>(action) ||
      std::holds_alternative<CampaignCounterReplacement>(action) ||
      std::holds_alternative<CampaignFlagReplacement>(action) ||
      std::holds_alternative<CampaignStageReplacement>(action) ||
      std::holds_alternative<CampaignOutcomeReplacement>(action) ||
      std::holds_alternative<ScriptDefinitionReplacement>(action) ||
      std::holds_alternative<EventDefinitionReplacement>(action) ||
      std::holds_alternative<FieldWorldReplacement>(action) ||
      std::holds_alternative<PresentationVisualReplacement>(action) ||
      std::holds_alternative<PresentationAnimationReplacement>(action) ||
      std::holds_alternative<PresentationSceneReplacement>(action) ||
      std::holds_alternative<PresentationFontReplacement>(action) ||
      std::holds_alternative<PresentationTextReplacement>(action) ||
      std::holds_alternative<PresentationUIReplacement>(action) ||
      std::holds_alternative<PresentationAudioReplacement>(action) ||
      std::holds_alternative<PresentationCueReplacement>(action) ||
      std::holds_alternative<PresentationShowReplacement>(action) ||
      std::holds_alternative<BattleProfileReplacement>(action))
    return CompositionOperationKind::Replace;
  if (std::holds_alternative<SyntheticTraitOverlay>(action) || std::holds_alternative<SyntheticOptionOverlay>(action) ||
      std::holds_alternative<CampaignStageOverlay>(action) || std::holds_alternative<CampaignOutcomeOverlay>(action))
    return CompositionOperationKind::Overlay;
  if (std::holds_alternative<DisableOperation>(action))
    return CompositionOperationKind::Disable;
  return CompositionOperationKind::Remove;
}

Core::Status ValidateOperationShape(const ContentOperation& operation, const ContentLimits& limits)
{
  if (!operation.target.Valid())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_identity",
                               "Composition operation has an invalid target identity");
  }
  if (const auto* battle = std::get_if<BattleProfileReplacement>(&operation.action))
  {
    if (battle->profile.id != operation.target)
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Battle profile replacement payload identity must match operation target");
    return ValidateBattleProfile(battle->profile, limits);
  }
  if (const auto* trait = std::get_if<SyntheticTraitReplacement>(&operation.action))
    return ValidateContentLabel(trait->label, limits);
  if (const auto* option = std::get_if<SyntheticOptionReplacement>(&operation.action))
  {
    const Core::Status labelStatus = ValidateContentLabel(option->label, limits);
    if (!labelStatus)
      return labelStatus;
    return ValidateReferenceFields(option->trait, limits);
  }
  if (const auto* trait = std::get_if<SyntheticTraitOverlay>(&operation.action))
  {
    if (!trait->label.has_value() && !trait->magnitude.has_value())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Trait overlay for '" + operation.target.Canonical() +
                                   "' must change at least one field");
    }
    if (trait->label.has_value())
      return ValidateContentLabel(*trait->label, limits);
    return Core::Status::Ok();
  }
  if (const auto* option = std::get_if<SyntheticOptionOverlay>(&operation.action))
  {
    if (!option->label.has_value() && !option->value.has_value() && !option->setTrait.has_value() &&
        !option->clearTrait)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.Canonical() +
                                   "' must change at least one field or the trait reference");
    }
    if (option->setTrait.has_value() && option->clearTrait)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.Canonical() +
                                   "' cannot set and clear the trait reference simultaneously");
    }
    if (option->label.has_value())
    {
      const Core::Status labelStatus = ValidateContentLabel(*option->label, limits);
      if (!labelStatus)
        return labelStatus;
    }
    return ValidateReferenceFields(option->setTrait, limits);
  }
  if (const auto* campaign = std::get_if<CampaignDefinitionReplacement>(&operation.action))
  {
    return ValidateCampaignDefinitionPayload(campaign->label, campaign->description, campaign->profileName,
                                             campaign->rootPackages, campaign->bootstrap, limits);
  }
  if (const auto* bootstrap = std::get_if<CampaignBootstrapReplacement>(&operation.action))
  {
    return ValidateCampaignBootstrapPayload(bootstrap->label, bootstrap->initialStage, bootstrap->initialCounters,
                                            bootstrap->initialFlags, limits, bootstrap->fieldWorld,
                                            bootstrap->presentation);
  }
  if (const auto* counter = std::get_if<CampaignCounterReplacement>(&operation.action))
  {
    return ValidateCampaignCounterPayload(counter->label, counter->minimum, counter->maximum, counter->initialValue,
                                          limits);
  }
  if (const auto* flag = std::get_if<CampaignFlagReplacement>(&operation.action))
    return ValidateCampaignFlagPayload(flag->label, limits);
  if (const auto* stage = std::get_if<CampaignStageReplacement>(&operation.action))
    return ValidateCampaignStagePayload(stage->label, stage->description, stage->transitions, limits);
  if (const auto* outcome = std::get_if<CampaignOutcomeReplacement>(&operation.action))
    return ValidateCampaignOutcomePayload(outcome->label, outcome->description, limits);
  if (const auto* script = std::get_if<ScriptDefinitionReplacement>(&operation.action))
    return ValidateScriptDefinitionPayload(script->label, script->description, script->source, script->entry,
                                           script->hostAPIVersion, script->requestedCapabilities, limits);
  if (const auto* event = std::get_if<EventDefinitionReplacement>(&operation.action))
    return ValidateEventDefinitionPayload(event->label, event->description, event->trigger, event->context,
                                          event->script, limits);
  if (const auto* fieldWorld = std::get_if<FieldWorldReplacement>(&operation.action))
    return ValidateFieldWorldPayload(fieldWorld->world, limits);
  if (const auto* visual = std::get_if<PresentationVisualReplacement>(&operation.action))
    return ValidatePresentationVisualPayload(visual->visual, limits);
  if (const auto* animation = std::get_if<PresentationAnimationReplacement>(&operation.action))
    return ValidatePresentationAnimationPayload(animation->animation, limits);
  if (const auto* scene = std::get_if<PresentationSceneReplacement>(&operation.action))
    return ValidatePresentationScenePayload(scene->scene, limits);
  if (const auto* font = std::get_if<PresentationFontReplacement>(&operation.action))
    return ValidatePresentationFontPayload(font->font, limits);
  if (const auto* text = std::get_if<PresentationTextReplacement>(&operation.action))
    return ValidatePresentationTextPayload(text->text, limits);
  if (const auto* ui = std::get_if<PresentationUIReplacement>(&operation.action))
    return ValidatePresentationUIPayload(ui->ui, limits);
  if (const auto* audio = std::get_if<PresentationAudioReplacement>(&operation.action))
    return ValidatePresentationAudioPayload(audio->audio, limits);
  if (const auto* cue = std::get_if<PresentationCueReplacement>(&operation.action))
    return ValidatePresentationCuePayload(cue->cue, limits);
  if (const auto* show = std::get_if<PresentationShowReplacement>(&operation.action))
    return ValidatePresentationShowPayload(show->show, limits);
  if (const auto* stageOverlay = std::get_if<CampaignStageOverlay>(&operation.action))
  {
    if (!stageOverlay->label.has_value() && !stageOverlay->description.has_value() &&
        !stageOverlay->transitions.has_value())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Stage overlay for '" + operation.target.Canonical() +
                                   "' must change at least one field");
    }
    std::string label = "campaign stage";
    std::string description;
    if (stageOverlay->label.has_value())
    {
      label = *stageOverlay->label;
      const Core::Status labelStatus = ValidateContentLabel(label, limits);
      if (!labelStatus)
        return labelStatus;
    }
    if (stageOverlay->description.has_value())
    {
      description = *stageOverlay->description;
      const Core::Status descriptionStatus = ValidateContentDescription(description, limits);
      if (!descriptionStatus)
        return descriptionStatus;
    }
    if (stageOverlay->transitions.has_value())
      return ValidateCampaignStagePayload(label, description, *stageOverlay->transitions, limits);
    return Core::Status::Ok();
  }
  if (const auto* outcomeOverlay = std::get_if<CampaignOutcomeOverlay>(&operation.action))
  {
    if (!outcomeOverlay->label.has_value() && !outcomeOverlay->description.has_value() &&
        !outcomeOverlay->success.has_value())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_operation",
                                 "Outcome overlay for '" + operation.target.Canonical() +
                                   "' must change at least one field");
    }
    if (outcomeOverlay->label.has_value())
    {
      const Core::Status labelStatus = ValidateContentLabel(*outcomeOverlay->label, limits);
      if (!labelStatus)
        return labelStatus;
    }
    if (outcomeOverlay->description.has_value())
      return ValidateContentDescription(*outcomeOverlay->description, limits);
  }
  return Core::Status::Ok();
}

} // namespace CT::Content
