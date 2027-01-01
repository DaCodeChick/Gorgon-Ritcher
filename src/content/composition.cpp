#include <ct/content/composition.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace ct::content
{

namespace
{

core::Status validate_reference_fields(const std::optional<ContentReference>& reference, const ContentLimits& limits)
{
  if (!reference.has_value())
    return core::Status::ok();
  const ContentReference& value = *reference;
  if (!value.expected_family.valid() || value.expected_family.value().size() > limits.max_family_length ||
      !value.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Composition operation contains a structurally invalid content reference");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(CompositionOperationKind kind) noexcept
{
  switch (kind)
  {
    case CompositionOperationKind::replace:
      return "replace";
    case CompositionOperationKind::overlay:
      return "overlay";
    case CompositionOperationKind::disable:
      return "disable";
    case CompositionOperationKind::remove:
      return "remove";
  }
  return "replace";
}

CompositionOperationKind operation_kind(const CompositionAction& action) noexcept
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
      std::holds_alternative<FieldWorldReplacement>(action))
    return CompositionOperationKind::replace;
  if (std::holds_alternative<SyntheticTraitOverlay>(action) || std::holds_alternative<SyntheticOptionOverlay>(action) ||
      std::holds_alternative<CampaignStageOverlay>(action) || std::holds_alternative<CampaignOutcomeOverlay>(action))
    return CompositionOperationKind::overlay;
  if (std::holds_alternative<DisableOperation>(action))
    return CompositionOperationKind::disable;
  return CompositionOperationKind::remove;
}

core::Status validate_operation_shape(const ContentOperation& operation, const ContentLimits& limits)
{
  if (!operation.target.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Composition operation has an invalid target identity");
  }
  if (const auto* trait = std::get_if<SyntheticTraitReplacement>(&operation.action))
    return validate_content_label(trait->label, limits);
  if (const auto* option = std::get_if<SyntheticOptionReplacement>(&operation.action))
  {
    const core::Status label_status = validate_content_label(option->label, limits);
    if (!label_status)
      return label_status;
    return validate_reference_fields(option->trait, limits);
  }
  if (const auto* trait = std::get_if<SyntheticTraitOverlay>(&operation.action))
  {
    if (!trait->label.has_value() && !trait->magnitude.has_value())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Trait overlay for '" + operation.target.canonical() +
                                   "' must change at least one field");
    }
    if (trait->label.has_value())
      return validate_content_label(*trait->label, limits);
    return core::Status::ok();
  }
  if (const auto* option = std::get_if<SyntheticOptionOverlay>(&operation.action))
  {
    if (!option->label.has_value() && !option->value.has_value() && !option->set_trait.has_value() &&
        !option->clear_trait)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.canonical() +
                                   "' must change at least one field or the trait reference");
    }
    if (option->set_trait.has_value() && option->clear_trait)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Option overlay for '" + operation.target.canonical() +
                                   "' cannot set and clear the trait reference simultaneously");
    }
    if (option->label.has_value())
    {
      const core::Status label_status = validate_content_label(*option->label, limits);
      if (!label_status)
        return label_status;
    }
    return validate_reference_fields(option->set_trait, limits);
  }
  if (const auto* campaign = std::get_if<CampaignDefinitionReplacement>(&operation.action))
  {
    return validate_campaign_definition_payload(campaign->label, campaign->description, campaign->profile_name,
                                                campaign->root_packages, campaign->bootstrap, limits);
  }
  if (const auto* bootstrap = std::get_if<CampaignBootstrapReplacement>(&operation.action))
  {
    return validate_campaign_bootstrap_payload(bootstrap->label, bootstrap->initial_stage, bootstrap->initial_counters,
                                               bootstrap->initial_flags, limits);
  }
  if (const auto* counter = std::get_if<CampaignCounterReplacement>(&operation.action))
  {
    return validate_campaign_counter_payload(counter->label, counter->minimum, counter->maximum, counter->initial_value,
                                             limits);
  }
  if (const auto* flag = std::get_if<CampaignFlagReplacement>(&operation.action))
    return validate_campaign_flag_payload(flag->label, limits);
  if (const auto* stage = std::get_if<CampaignStageReplacement>(&operation.action))
    return validate_campaign_stage_payload(stage->label, stage->description, stage->transitions, limits);
  if (const auto* outcome = std::get_if<CampaignOutcomeReplacement>(&operation.action))
    return validate_campaign_outcome_payload(outcome->label, outcome->description, limits);
  if (const auto* script = std::get_if<ScriptDefinitionReplacement>(&operation.action))
    return validate_script_definition_payload(script->label, script->description, script->source, script->entry,
                                              script->host_api_version, script->requested_capabilities, limits);
  if (const auto* event = std::get_if<EventDefinitionReplacement>(&operation.action))
    return validate_event_definition_payload(event->label, event->description, event->trigger, event->context,
                                             event->script, limits);
  if (const auto* field_world = std::get_if<FieldWorldReplacement>(&operation.action))
    return validate_field_world_payload(field_world->world, limits);
  if (const auto* stage_overlay = std::get_if<CampaignStageOverlay>(&operation.action))
  {
    if (!stage_overlay->label.has_value() && !stage_overlay->description.has_value() &&
        !stage_overlay->transitions.has_value())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Stage overlay for '" + operation.target.canonical() +
                                   "' must change at least one field");
    }
    std::string label = "campaign stage";
    std::string description;
    if (stage_overlay->label.has_value())
    {
      label = *stage_overlay->label;
      const core::Status label_status = validate_content_label(label, limits);
      if (!label_status)
        return label_status;
    }
    if (stage_overlay->description.has_value())
    {
      description = *stage_overlay->description;
      const core::Status description_status = validate_content_description(description, limits);
      if (!description_status)
        return description_status;
    }
    if (stage_overlay->transitions.has_value())
      return validate_campaign_stage_payload(label, description, *stage_overlay->transitions, limits);
    return core::Status::ok();
  }
  if (const auto* outcome_overlay = std::get_if<CampaignOutcomeOverlay>(&operation.action))
  {
    if (!outcome_overlay->label.has_value() && !outcome_overlay->description.has_value() &&
        !outcome_overlay->success.has_value())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_operation",
                                 "Outcome overlay for '" + operation.target.canonical() +
                                   "' must change at least one field");
    }
    if (outcome_overlay->label.has_value())
    {
      const core::Status label_status = validate_content_label(*outcome_overlay->label, limits);
      if (!label_status)
        return label_status;
    }
    if (outcome_overlay->description.has_value())
      return validate_content_description(*outcome_overlay->description, limits);
  }
  return core::Status::ok();
}

} // namespace ct::content
