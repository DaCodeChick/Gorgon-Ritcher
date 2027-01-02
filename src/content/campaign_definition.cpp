#include "content_text.hpp"

#include <ct/content/campaign_definition.hpp>
#include <ct/content/definition.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace CT::Content
{

namespace
{

Core::Status CheckReference(const ContentReference& reference, std::string_view requiredFamily, std::string_view field,
                            const ContentLimits& limits)
{
  if (!Detail::ReferenceShapeValid(reference, limits))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Field '" + std::string(field) + "' has an invalid or missing content reference");
  }
  if (requiredFamily.empty())
    return Core::Status::Ok();
  if (reference.expectedFamily.Value() != requiredFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Field '" + std::string(field) + "' expects family '" +
                                 reference.expectedFamily.Value() + "' but references of this field require family '" +
                                 std::string(requiredFamily) + "'");
  }
  return Core::Status::Ok();
}

Core::Status LimitError(std::string_view what, std::size_t count, std::size_t limit)
{
  return Detail::ContentLimitError("Campaign", what, count, limit);
}

Core::Status ValidateTransition(const CampaignTransition& transition, std::size_t index, const ContentLimits& limits)
{
  const Core::Status inputStatus = ValidateCampaignInput(transition.input, limits);
  if (!inputStatus)
  {
    const Core::Diagnostic& diagnostic = inputStatus.Diagnostics().front();
    return Core::Status::Error(diagnostic.category, diagnostic.code,
                               "Transition " + std::to_string(index) + ": " + diagnostic.message);
  }
  if (transition.conditions.size() > limits.maxConditionsPerTransition)
    return LimitError("conditions per transition", transition.conditions.size(), limits.maxConditionsPerTransition);
  if (transition.effects.size() > limits.maxEffectsPerTransition)
    return LimitError("effects per transition", transition.effects.size(), limits.maxEffectsPerTransition);

  for (std::size_t conditionIndex = 0; conditionIndex < transition.conditions.size(); ++conditionIndex)
  {
    const CampaignCondition& condition = transition.conditions[conditionIndex];
    std::string_view required = CampaignCounterFamily;
    if (condition.kind == CampaignConditionKind::FlagEquals)
      required = CampaignFlagFamily;
    const Core::Status shape = CheckReference(condition.target, required, "condition", limits);
    if (!shape)
    {
      const Core::Diagnostic& diagnostic = shape.Diagnostics().front();
      return Core::Status::Error(diagnostic.category, diagnostic.code,
                                 "Transition '" + transition.input + "' condition " + std::to_string(conditionIndex) +
                                   ": " + diagnostic.message);
    }
    if (condition.kind == CampaignConditionKind::FlagEquals && condition.value != 0 && condition.value != 1)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                 "Transition '" + transition.input + "' flag condition " +
                                   std::to_string(conditionIndex) + " requires value 0 or 1");
    }
  }
  for (std::size_t effectIndex = 0; effectIndex < transition.effects.size(); ++effectIndex)
  {
    const CampaignEffect& effect = transition.effects[effectIndex];
    std::string_view required = CampaignCounterFamily;
    if (effect.kind == CampaignEffectKind::FlagSet)
      required = CampaignFlagFamily;
    const Core::Status shape = CheckReference(effect.target, required, "effect", limits);
    if (!shape)
    {
      const Core::Diagnostic& diagnostic = shape.Diagnostics().front();
      return Core::Status::Error(diagnostic.category, diagnostic.code,
                                 "Transition '" + transition.input + "' effect " + std::to_string(effectIndex) + ": " +
                                   diagnostic.message);
    }
    if (effect.kind == CampaignEffectKind::FlagSet && effect.value != 0 && effect.value != 1)
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                 "Transition '" + transition.input + "' flag effect " + std::to_string(effectIndex) +
                                   " requires value 0 or 1");
    }
  }
  if (!Detail::ReferenceShapeValid(transition.target, limits))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Transition '" + transition.input + "' has an invalid or missing target reference");
  }
  const std::string_view targetFamily = transition.target.target.Family().Value();
  if (targetFamily != CampaignStageFamily && targetFamily != CampaignOutcomeFamily)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                               "Transition '" + transition.input + "' target '" + transition.target.target.Canonical() +
                                 "' must use family 'campaign.stage' or 'campaign.outcome'");
  }
  if (transition.target.expectedFamily != transition.target.target.Family())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_reference",
                               "Transition '" + transition.input + "' target reference expects family '" +
                                 transition.target.expectedFamily.Value() + "' but target '" +
                                 transition.target.target.Canonical() + "' has family '" + std::string(targetFamily) +
                                 "'");
  }
  return Core::Status::Ok();
}

} // namespace

const char* ToString(CampaignConditionKind kind) noexcept
{
  switch (kind)
  {
    case CampaignConditionKind::CounterAtLeast:
      return "counter_at_least";
    case CampaignConditionKind::CounterAtMost:
      return "counter_at_most";
    case CampaignConditionKind::CounterEquals:
      return "counter_equals";
    case CampaignConditionKind::FlagEquals:
      return "flag_equals";
  }
  return "counter_at_least";
}

const char* ToString(CampaignEffectKind kind) noexcept
{
  switch (kind)
  {
    case CampaignEffectKind::CounterAdd:
      return "counter_add";
    case CampaignEffectKind::CounterSet:
      return "counter_set";
    case CampaignEffectKind::FlagSet:
      return "flag_set";
  }
  return "counter_add";
}

Core::Status ValidateContentDescription(std::string_view description, const ContentLimits& limits)
{
  if (description.size() > limits.maxDescriptionLength || Detail::HasAsciiControl(description))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_description",
                               "Invalid content description '" + Detail::DiagnosticExcerpt(description) +
                                 "': expected text without ASCII control bytes, within " +
                                 std::to_string(limits.maxDescriptionLength) + " bytes");
  }
  return Core::Status::Ok();
}

Core::Status ValidateCampaignInput(std::string_view input, const ContentLimits& limits)
{
  if (!Detail::ValidLowerToken(input, false) || input.size() > limits.maxInputNameLength)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                               "Invalid campaign input '" + Detail::DiagnosticExcerpt(input) +
                                 "': expected lowercase letter followed by lowercase letters, digits or underscores, "
                                 "within " +
                                 std::to_string(limits.maxInputNameLength) + " bytes");
  }
  return Core::Status::Ok();
}

Core::Status ValidateCampaignDefinitionPayload(std::string_view label, std::string_view description,
                                               std::string_view profileName, const std::vector<PackageID>& rootPackages,
                                               const ContentReference& bootstrap, const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(description, limits);
  if (!status)
    return status;
  if (!Detail::ValidProfileName(profileName, limits))
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_profile",
                               "Invalid campaign profile name '" + Detail::DiagnosticExcerpt(profileName) +
                                 "': expected a lowercase ASCII letter followed by lowercase letters, digits, '_', "
                                 "'-' or '.', within " +
                                 std::to_string(limits.maxProfileNameLength) + " bytes");
  }
  if (rootPackages.empty())
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                               "Campaign definition must declare at least one root package");
  }
  if (rootPackages.size() > limits.maxCampaignRootPackages)
    return LimitError("campaign root packages", rootPackages.size(), limits.maxCampaignRootPackages);
  for (std::size_t index = 0; index < rootPackages.size(); ++index)
  {
    if (!rootPackages[index].Valid())
    {
      return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                 "Campaign definition declares an invalid root package identifier");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (rootPackages[prior] == rootPackages[index])
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                                   "Campaign definition lists root package '" + rootPackages[index].Value() +
                                     "' more than once");
      }
    }
  }
  return CheckReference(bootstrap, CampaignBootstrapFamily, "bootstrap", limits);
}

Core::Status ValidateCampaignBootstrapPayload(std::string_view label, const ContentReference& initialStage,
                                              const std::vector<CampaignCounterInitial>& initialCounters,
                                              const std::vector<CampaignFlagInitial>& initialFlags,
                                              const ContentLimits& limits,
                                              const std::optional<ContentReference>& fieldWorld,
                                              const std::optional<ContentReference>& presentation)
{
  Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  status = CheckReference(initialStage, CampaignStageFamily, "initial_stage", limits);
  if (!status)
    return status;
  if (fieldWorld.has_value())
  {
    status = CheckReference(*fieldWorld, FieldWorldFamily, "field", limits);
    if (!status)
      return status;
  }
  if (presentation.has_value())
  {
    status = CheckReference(*presentation, PresentationShowFamily, "presentation", limits);
    if (!status)
      return status;
  }
  if (initialCounters.size() + initialFlags.size() > limits.maxBootstrapEntries)
    return LimitError("bootstrap initial entries", initialCounters.size() + initialFlags.size(),
                      limits.maxBootstrapEntries);
  for (std::size_t index = 0; index < initialCounters.size(); ++index)
  {
    status = CheckReference(initialCounters[index].counter, CampaignCounterFamily, "initial_counter", limits);
    if (!status)
    {
      const Core::Diagnostic& diagnostic = status.Diagnostics().front();
      return Core::Status::Error(diagnostic.category, diagnostic.code,
                                 "Initial counter entry " + std::to_string(index) + ": " + diagnostic.message);
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (initialCounters[prior].counter.target == initialCounters[index].counter.target)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_initial_state",
                                   "Bootstrap lists initial value for counter '" +
                                     initialCounters[index].counter.target.Canonical() + "' more than once");
      }
    }
  }
  for (std::size_t index = 0; index < initialFlags.size(); ++index)
  {
    status = CheckReference(initialFlags[index].flag, CampaignFlagFamily, "initial_flag", limits);
    if (!status)
    {
      const Core::Diagnostic& diagnostic = status.Diagnostics().front();
      return Core::Status::Error(diagnostic.category, diagnostic.code,
                                 "Initial flag entry " + std::to_string(index) + ": " + diagnostic.message);
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (initialFlags[prior].flag.target == initialFlags[index].flag.target)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_initial_state",
                                   "Bootstrap lists initial value for flag '" +
                                     initialFlags[index].flag.target.Canonical() + "' more than once");
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status ValidateCampaignCounterPayload(std::string_view label, std::int64_t minimum, std::int64_t maximum,
                                            std::int64_t initialValue, const ContentLimits& limits)
{
  const Core::Status labelStatus = ValidateContentLabel(label, limits);
  if (!labelStatus)
    return labelStatus;
  if (minimum > maximum)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                               "Campaign counter '" + std::string(label) + "' declares minimum greater than maximum");
  }
  if (initialValue < minimum || initialValue > maximum)
  {
    return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_campaign_definition",
                               "Campaign counter '" + std::string(label) +
                                 "' initial value is outside its declared range");
  }
  return Core::Status::Ok();
}

Core::Status ValidateCampaignFlagPayload(std::string_view label, const ContentLimits& limits)
{
  return ValidateContentLabel(label, limits);
}

Core::Status ValidateCampaignStagePayload(std::string_view label, std::string_view description,
                                          const std::vector<CampaignTransition>& transitions,
                                          const ContentLimits& limits)
{
  Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  status = ValidateContentDescription(description, limits);
  if (!status)
    return status;
  if (transitions.size() > limits.maxTransitionsPerStage)
    return LimitError("transitions per stage", transitions.size(), limits.maxTransitionsPerStage);
  for (std::size_t index = 0; index < transitions.size(); ++index)
  {
    status = ValidateTransition(transitions[index], index, limits);
    if (!status)
      return status;
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (transitions[prior].input == transitions[index].input)
      {
        return Core::Status::Error(Core::ErrorCategory::Validation, "content.duplicate_transition",
                                   "Stage '" + std::string(label) + "' declares transition input '" +
                                     transitions[index].input + "' more than once");
      }
    }
  }
  return Core::Status::Ok();
}

Core::Status ValidateCampaignOutcomePayload(std::string_view label, std::string_view description,
                                            const ContentLimits& limits)
{
  const Core::Status status = ValidateContentLabel(label, limits);
  if (!status)
    return status;
  return ValidateContentDescription(description, limits);
}

Core::Status ValidateNewCampaignDefinition(const CampaignDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignDefinitionFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignDefinitionPayload(definition.label, definition.description, definition.profileName,
                                           definition.rootPackages, definition.bootstrap, limits);
}

Core::Status ValidateNewCampaignDefinition(const CampaignBootstrapDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignBootstrapFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignBootstrapPayload(definition.label, definition.initialStage, definition.initialCounters,
                                          definition.initialFlags, limits, definition.fieldWorld,
                                          definition.presentation);
}

Core::Status ValidateNewCampaignDefinition(const CampaignCounterDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignCounterFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignCounterPayload(definition.label, definition.minimum, definition.maximum,
                                        definition.initialValue, limits);
}

Core::Status ValidateNewCampaignDefinition(const CampaignFlagDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignFlagFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignFlagPayload(definition.label, limits);
}

Core::Status ValidateNewCampaignDefinition(const CampaignStageDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignStageFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignStagePayload(definition.label, definition.description, definition.transitions, limits);
}

Core::Status ValidateNewCampaignDefinition(const CampaignOutcomeDefinition& definition, const ContentLimits& limits)
{
  const Core::Status identityStatus = Detail::CheckDefinitionFamily(definition.id, CampaignOutcomeFamily);
  if (!identityStatus)
    return identityStatus;
  return ValidateCampaignOutcomePayload(definition.label, definition.description, limits);
}

} // namespace CT::Content
