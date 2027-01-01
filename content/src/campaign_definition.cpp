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

bool valid_label_chars(std::string_view text) noexcept
{
  for (const char character : text)
  {
    const unsigned char value = static_cast<unsigned char>(character);
    if (value < 0x20u || value == 0x7Fu)
      return false;
  }
  return true;
}

std::string excerpt(std::string_view text)
{
  constexpr char digits[] = "0123456789ABCDEF";
  std::string result;
  const std::size_t limit = text.size() < 48u ? text.size() : 48u;
  for (std::size_t index = 0; index < limit; ++index)
  {
    const unsigned char value = static_cast<unsigned char>(text[index]);
    if (value >= 0x20u && value <= 0x7Eu && value != '\\')
      result.push_back(static_cast<char>(value));
    else
    {
      result += "\\x";
      result.push_back(digits[(value >> 4u) & 0x0Fu]);
      result.push_back(digits[value & 0x0Fu]);
    }
  }
  if (text.size() > limit)
    result += "...";
  return result;
}

bool valid_profile_name(std::string_view name, const ContentLimits& limits) noexcept
{
  if (name.empty() || name.size() > limits.max_profile_name_length)
    return false;
  if (name.front() < 'a' || name.front() > 'z')
    return false;
  for (std::size_t index = 1; index < name.size(); ++index)
  {
    const char character = name[index];
    const bool valid = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
                       character == '_' || character == '-' || character == '.';
    if (!valid)
      return false;
  }
  return true;
}

bool valid_reference_shape(const ContentReference& reference, const ContentLimits& limits) noexcept
{
  return reference.expected_family.valid() && reference.expected_family.value().size() <= limits.max_family_length &&
         reference.target.valid() &&
         reference.target.canonical().size() <=
           limits.max_namespace_length + limits.max_family_length + limits.max_local_name_length + 2u;
}

core::Status check_reference(const ContentReference& reference, std::string_view required_family,
                             std::string_view field, const ContentLimits& limits)
{
  if (!valid_reference_shape(reference, limits))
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
  if (!valid_reference_shape(transition.target, limits))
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
  if (description.size() > limits.max_description_length || !valid_label_chars(description))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_description",
                               "Invalid content description '" + excerpt(description) +
                                 "': expected text without ASCII control bytes, within " +
                                 std::to_string(limits.max_description_length) + " bytes");
  }
  return core::Status::ok();
}

core::Status validate_campaign_input(std::string_view input, const ContentLimits& limits)
{
  bool valid =
    !input.empty() && input.size() <= limits.max_input_name_length && input.front() >= 'a' && input.front() <= 'z';
  for (std::size_t index = 1; valid && index < input.size(); ++index)
  {
    const char character = input[index];
    valid = (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_';
  }
  if (!valid)
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_campaign_definition",
                               "Invalid campaign input '" + excerpt(input) +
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
  if (!valid_profile_name(profile_name, limits))
  {
    return core::Status::error(core::ErrorCategory::validation, "content.invalid_profile",
                               "Invalid campaign profile name '" + excerpt(profile_name) +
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
                                                 const ContentLimits& limits)
{
  core::Status status = validate_content_label(label, limits);
  if (!status)
    return status;
  status = check_reference(initial_stage, kCampaignStageFamily, "initial_stage", limits);
  if (!status)
    return status;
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
                                             definition.initial_flags, limits);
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
