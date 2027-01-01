#include "content_text.hpp"

#include <ct/content/campaign_definition.hpp>
#include <ct/content/definition.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ct::content
{

namespace
{

core::Status check_reference(const ContentReference& reference, std::string_view required_family,
                             std::string_view field, const ContentLimits& limits)
{
  if (!detail::reference_shape_valid(reference, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Field '" + std::string(field) + "' has an invalid or missing content reference");
  }
  if (required_family.empty())
    return core::Status::ok();
  if (reference.expected_family.value() != required_family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Field '" + std::string(field) + "' expects family '" +
                                 reference.expected_family.value() + "' but references of this field require family '" +
                                 std::string(required_family) + "'");
  }
  return core::Status::ok();
}

core::Status limit_error(std::string_view what, std::size_t count, std::size_t limit)
{
  return core::Status::error(core::ErrorCategory::resource_exhausted, "content.limit_exceeded",
                             "Campaign content exceeds " + std::string(what) + ": " + std::to_string(count) +
                               " declared, limit " + std::to_string(limit));
}

core::Status validate_transition(const CampaignTransition& transition, std::size_t index, const ContentLimits& limits)
{
  const core::Status input_status = validate_campaign_input(transition.input, limits);
  if (!input_status)
  {
    const core::Diagnostic& diagnostic = input_status.diagnostics().front();
    return core::Status::error(diagnostic.category, diagnostic.code,
                               "Transition " + std::to_string(index) + ": " + diagnostic.message);
  }
  if (transition.conditions.size() > limits.max_conditions_per_transition)
    return limit_error("conditions per transition", transition.conditions.size(), limits.max_conditions_per_transition);
  if (transition.effects.size() > limits.max_effects_per_transition)
    return limit_error("effects per transition", transition.effects.size(), limits.max_effects_per_transition);

  for (std::size_t condition_index = 0; condition_index < transition.conditions.size(); ++condition_index)
  {
    const CampaignCondition& condition = transition.conditions[condition_index];
    std::string_view required = kCampaignCounterFamily;
    if (condition.kind == CampaignConditionKind::flag_equals)
      required = kCampaignFlagFamily;
    const core::Status shape = check_reference(condition.target, required, "condition", limits);
    if (!shape)
    {
      const core::Diagnostic& diagnostic = shape.diagnostics().front();
      return core::Status::error(diagnostic.category, diagnostic.code,
                                 "Transition '" + transition.input + "' condition " + std::to_string(condition_index) +
                                   ": " + diagnostic.message);
    }
    if (condition.kind == CampaignConditionKind::flag_equals && condition.value != 0 && condition.value != 1)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                 "Transition '" + transition.input + "' flag condition " +
                                   std::to_string(condition_index) + " requires value 0 or 1");
    }
  }
  for (std::size_t effect_index = 0; effect_index < transition.effects.size(); ++effect_index)
  {
    const CampaignEffect& effect = transition.effects[effect_index];
    std::string_view required = kCampaignCounterFamily;
    if (effect.kind == CampaignEffectKind::flag_set)
      required = kCampaignFlagFamily;
    const core::Status shape = check_reference(effect.target, required, "effect", limits);
    if (!shape)
    {
      const core::Diagnostic& diagnostic = shape.diagnostics().front();
      return core::Status::error(diagnostic.category, diagnostic.code,
                                 "Transition '" + transition.input + "' effect " + std::to_string(effect_index) + ": " +
                                   diagnostic.message);
    }
    if (effect.kind == CampaignEffectKind::flag_set && effect.value != 0 && effect.value != 1)
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                 "Transition '" + transition.input + "' flag effect " + std::to_string(effect_index) +
                                   " requires value 0 or 1");
    }
  }
  if (!detail::reference_shape_valid(transition.target, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Transition '" + transition.input + "' has an invalid or missing target reference");
  }
  const std::string_view target_family = transition.target.target.family().value();
  if (target_family != kCampaignStageFamily && target_family != kCampaignOutcomeFamily)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Transition '" + transition.input + "' target '" + transition.target.target.canonical() +
                                 "' must use family 'campaign.stage' or 'campaign.outcome'");
  }
  if (transition.target.expected_family != transition.target.target.family())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_reference",
                               "Transition '" + transition.input + "' target reference expects family '" +
                                 transition.target.expected_family.value() + "' but target '" +
                                 transition.target.target.canonical() + "' has family '" + std::string(target_family) +
                                 "'");
  }
  return core::Status::ok();
}

core::Status check_identity_family(const ContentId& id, std::string_view family, std::string_view payload_family)
{
  if (!id.valid())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_identity",
                               "Content definition has an invalid identity");
  }
  if (id.family().value() != family)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.definition_family_mismatch",
                               "Definition '" + id.canonical() + "' declares family '" + id.family().value() +
                                 "' but its typed payload family is '" + std::string(payload_family) + "'");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(CampaignConditionKind kind) noexcept
{
  switch (kind)
  {
    case CampaignConditionKind::counter_at_least:
      return "counter_at_least";
    case CampaignConditionKind::counter_at_most:
      return "counter_at_most";
    case CampaignConditionKind::counter_equals:
      return "counter_equals";
    case CampaignConditionKind::flag_equals:
      return "flag_equals";
  }
  return "counter_at_least";
}

const char* to_string(CampaignEffectKind kind) noexcept
{
  switch (kind)
  {
    case CampaignEffectKind::counter_add:
      return "counter_add";
    case CampaignEffectKind::counter_set:
      return "counter_set";
    case CampaignEffectKind::flag_set:
      return "flag_set";
  }
  return "counter_add";
}

core::Status validate_content_description(std::string_view description, const ContentLimits& limits)
{
  if (description.size() > limits.max_description_length || detail::has_ascii_control(description))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_description",
                               "Invalid content description '" + detail::diagnostic_excerpt(description) +
                                 "': expected text without ASCII control bytes, within " +
                                 std::to_string(limits.max_description_length) + " bytes");
  }
  return core::Status::ok();
}

core::Status validate_campaign_input(std::string_view input, const ContentLimits& limits)
{
  if (!detail::valid_lower_token(input, false) || input.size() > limits.max_input_name_length)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Invalid campaign input '" + detail::diagnostic_excerpt(input) +
                                 "': expected lowercase letter followed by lowercase letters, digits or underscores, "
                                 "within " +
                                 std::to_string(limits.max_input_name_length) + " bytes");
  }
  return core::Status::ok();
}

core::Status validate_campaign_definition_payload(std::string_view label, std::string_view description,
                                                  std::string_view profile_name,
                                                  const std::vector<PackageId>& root_packages,
                                                  const ContentReference& bootstrap, const ContentLimits& limits)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = validate_content_description(description, limits);
  if (!status)
    return status;
  if (!detail::valid_profile_name(profile_name, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                               "Invalid campaign profile name '" + detail::diagnostic_excerpt(profile_name) +
                                 "': expected a lowercase ASCII letter followed by lowercase letters, digits, '_', "
                                 "'-' or '.', within " +
                                 std::to_string(limits.max_profile_name_length) + " bytes");
  }
  if (root_packages.empty())
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Campaign definition must declare at least one root package");
  }
  if (root_packages.size() > limits.max_campaign_root_packages)
    return limit_error("campaign root packages", root_packages.size(), limits.max_campaign_root_packages);
  for (std::size_t index = 0; index < root_packages.size(); ++index)
  {
    if (!root_packages[index].valid())
    {
      return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                 "Campaign definition declares an invalid root package identifier");
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (root_packages[prior] == root_packages[index])
      {
        return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                                   "Campaign definition lists root package '" + root_packages[index].value() +
                                     "' more than once");
      }
    }
  }
  return check_reference(bootstrap, kCampaignBootstrapFamily, "bootstrap", limits);
}

core::Status validate_campaign_bootstrap_payload(std::string_view label, const ContentReference& initial_stage,
                                                 const std::vector<CampaignCounterInitial>& initial_counters,
                                                 const std::vector<CampaignFlagInitial>& initial_flags,
                                                 const ContentLimits& limits,
                                                 const std::optional<ContentReference>& field_world,
                                                 const std::optional<ContentReference>& presentation)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = check_reference(initial_stage, kCampaignStageFamily, "initial_stage", limits);
  if (!status)
    return status;
  if (field_world.has_value())
  {
    status = check_reference(*field_world, kFieldWorldFamily, "field", limits);
    if (!status)
      return status;
  }
  if (presentation.has_value())
  {
    status = check_reference(*presentation, kPresentationShowFamily, "presentation", limits);
    if (!status)
      return status;
  }
  if (initial_counters.size() + initial_flags.size() > limits.max_bootstrap_entries)
    return limit_error("bootstrap initial entries", initial_counters.size() + initial_flags.size(),
                       limits.max_bootstrap_entries);
  for (std::size_t index = 0; index < initial_counters.size(); ++index)
  {
    status = check_reference(initial_counters[index].counter, kCampaignCounterFamily, "initial_counter", limits);
    if (!status)
    {
      const core::Diagnostic& diagnostic = status.diagnostics().front();
      return core::Status::error(diagnostic.category, diagnostic.code,
                                 "Initial counter entry " + std::to_string(index) + ": " + diagnostic.message);
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (initial_counters[prior].counter.target == initial_counters[index].counter.target)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_initial_state",
                                   "Bootstrap lists initial value for counter '" +
                                     initial_counters[index].counter.target.canonical() + "' more than once");
      }
    }
  }
  for (std::size_t index = 0; index < initial_flags.size(); ++index)
  {
    status = check_reference(initial_flags[index].flag, kCampaignFlagFamily, "initial_flag", limits);
    if (!status)
    {
      const core::Diagnostic& diagnostic = status.diagnostics().front();
      return core::Status::error(diagnostic.category, diagnostic.code,
                                 "Initial flag entry " + std::to_string(index) + ": " + diagnostic.message);
    }
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (initial_flags[prior].flag.target == initial_flags[index].flag.target)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_initial_state",
                                   "Bootstrap lists initial value for flag '" +
                                     initial_flags[index].flag.target.canonical() + "' more than once");
      }
    }
  }
  return core::Status::ok();
}

core::Status validate_campaign_counter_payload(std::string_view label, std::int64_t minimum, std::int64_t maximum,
                                               std::int64_t initial_value, const ContentLimits& limits)
{
  const core::Status label_status = validate_content_label(label, limits);
  if (!label_status)
    return label_status;
  if (minimum > maximum)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Campaign counter '" + std::string(label) + "' declares minimum greater than maximum");
  }
  if (initial_value < minimum || initial_value > maximum)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Campaign counter '" + std::string(label) +
                                 "' initial value is outside its declared range");
  }
  return core::Status::ok();
}

core::Status validate_campaign_flag_payload(std::string_view label, const ContentLimits& limits)
{
  return validate_content_label(label, limits);
}

core::Status validate_campaign_stage_payload(std::string_view label, std::string_view description,
                                             const std::vector<CampaignTransition>& transitions,
                                             const ContentLimits& limits)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = validate_content_description(description, limits);
  if (!status)
    return status;
  if (transitions.size() > limits.max_transitions_per_stage)
    return limit_error("transitions per stage", transitions.size(), limits.max_transitions_per_stage);
  for (std::size_t index = 0; index < transitions.size(); ++index)
  {
    status = validate_transition(transitions[index], index, limits);
    if (!status)
      return status;
    for (std::size_t prior = 0; prior < index; ++prior)
    {
      if (transitions[prior].input == transitions[index].input)
      {
        return core::Status::error(core::ErrorCategory::validation, "content.duplicate_transition",
                                   "Stage '" + std::string(label) + "' declares transition input '" +
                                     transitions[index].input + "' more than once");
      }
    }
  }
  return core::Status::ok();
}

core::Status validate_campaign_outcome_payload(std::string_view label, std::string_view description,
                                               const ContentLimits& limits)
{
  const core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  return validate_content_description(description, limits);
}

core::Status validate_new_campaign_definition(const CampaignDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status =
    check_identity_family(definition.id, kCampaignDefinitionFamily, kCampaignDefinitionFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_definition_payload(definition.label, definition.description, definition.profile_name,
                                              definition.root_packages, definition.bootstrap, limits);
}

core::Status validate_new_campaign_definition(const CampaignBootstrapDefinition& definition,
                                              const ContentLimits& limits)
{
  const core::Status identity_status =
    check_identity_family(definition.id, kCampaignBootstrapFamily, kCampaignBootstrapFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_bootstrap_payload(definition.label, definition.initial_stage, definition.initial_counters,
                                             definition.initial_flags, limits, definition.field_world,
                                             definition.presentation);
}

core::Status validate_new_campaign_definition(const CampaignCounterDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status =
    check_identity_family(definition.id, kCampaignCounterFamily, kCampaignCounterFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_counter_payload(definition.label, definition.minimum, definition.maximum,
                                           definition.initial_value, limits);
}

core::Status validate_new_campaign_definition(const CampaignFlagDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kCampaignFlagFamily, kCampaignFlagFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_flag_payload(definition.label, limits);
}

core::Status validate_new_campaign_definition(const CampaignStageDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status = check_identity_family(definition.id, kCampaignStageFamily, kCampaignStageFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_stage_payload(definition.label, definition.description, definition.transitions, limits);
}

core::Status validate_new_campaign_definition(const CampaignOutcomeDefinition& definition, const ContentLimits& limits)
{
  const core::Status identity_status =
    check_identity_family(definition.id, kCampaignOutcomeFamily, kCampaignOutcomeFamily);
  if (!identity_status)
    return identity_status;
  return validate_campaign_outcome_payload(definition.label, definition.description, limits);
}

} // namespace ct::content
