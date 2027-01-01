#include <ct/campaign/campaign_session.hpp>
#include <ct/core/fixed_width.hpp>
#include <ct/core/hash.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace ct::campaign
{
namespace
{

constexpr std::string_view kCampaignStream = "campaign";

core::Status invalid_campaign(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, std::move(code), std::move(message));
}

core::Status invalid_state(std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, "campaign.invalid_state", std::move(message));
}

core::Status refused(std::string code, std::string message)
{
  return core::Status::error(core::ErrorCategory::refused, std::move(code), std::move(message));
}

core::Status contextualize(core::Status status, const content::ContentId& campaign_id)
{
  if (status.is_ok())
    return status;
  const auto& diagnostics = status.diagnostics();
  if (diagnostics.empty())
    return status;
  return core::Status::error(diagnostics.front().category, diagnostics.front().code,
                             "Campaign '" + campaign_id.canonical() + "': " + diagnostics.front().message);
}

std::string_view family_for(content::CampaignConditionKind kind) noexcept
{
  switch (kind)
  {
    case content::CampaignConditionKind::flag_equals:
      return content::kCampaignFlagFamily;
    case content::CampaignConditionKind::counter_at_least:
    case content::CampaignConditionKind::counter_at_most:
    case content::CampaignConditionKind::counter_equals:
      return content::kCampaignCounterFamily;
  }
  return content::kCampaignCounterFamily;
}

std::string_view family_for(content::CampaignEffectKind kind) noexcept
{
  switch (kind)
  {
    case content::CampaignEffectKind::flag_set:
      return content::kCampaignFlagFamily;
    case content::CampaignEffectKind::counter_add:
    case content::CampaignEffectKind::counter_set:
      return content::kCampaignCounterFamily;
  }
  return content::kCampaignCounterFamily;
}

core::Status check_reference_family(const content::ContentReference& reference, std::string_view expected_family,
                                    const std::string& context)
{
  if (!reference.structurally_valid())
    return invalid_campaign("content.invalid_campaign_definition", context + " has a structurally invalid reference");
  if (reference.expected_family.value() != expected_family)
    return invalid_campaign("content.invalid_campaign_definition",
                            context + " expects family '" + std::string(reference.expected_family.value()) +
                              "' but requires '" + std::string(expected_family) + "'");
  if (reference.target.family().value() != expected_family)
    return invalid_campaign("content.invalid_campaign_definition",
                            context + " targets identity '" + reference.target.canonical() + "' whose family is '" +
                              reference.target.family().value() + "' instead of '" + std::string(expected_family) +
                              "'");
  return core::Status::ok();
}

CampaignStateCounter* find_counter(std::vector<CampaignStateCounter>& counters, const content::ContentId& id) noexcept
{
  const auto iterator =
    std::lower_bound(counters.begin(), counters.end(), id,
                     [](const CampaignStateCounter& entry, const content::ContentId& key) { return entry.id < key; });
  if (iterator == counters.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const CampaignStateCounter* find_counter(const std::vector<CampaignStateCounter>& counters,
                                         const content::ContentId& id) noexcept
{
  const auto iterator =
    std::lower_bound(counters.begin(), counters.end(), id,
                     [](const CampaignStateCounter& entry, const content::ContentId& key) { return entry.id < key; });
  if (iterator == counters.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

CampaignStateFlag* find_flag(std::vector<CampaignStateFlag>& flags, const content::ContentId& id) noexcept
{
  const auto iterator =
    std::lower_bound(flags.begin(), flags.end(), id,
                     [](const CampaignStateFlag& entry, const content::ContentId& key) { return entry.id < key; });
  if (iterator == flags.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const CampaignStateFlag* find_flag(const std::vector<CampaignStateFlag>& flags, const content::ContentId& id) noexcept
{
  const auto iterator =
    std::lower_bound(flags.begin(), flags.end(), id,
                     [](const CampaignStateFlag& entry, const content::ContentId& key) { return entry.id < key; });
  if (iterator == flags.end() || iterator->id != id)
    return nullptr;
  return &*iterator;
}

const content::CampaignCounterDefinition* find_counter_definition(const content::ResolvedContent& resolved,
                                                                  const content::ContentId& id) noexcept
{
  const auto* definition = resolved.find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<content::CampaignCounterDefinition>(definition);
}

const content::CampaignFlagDefinition* find_flag_definition(const content::ResolvedContent& resolved,
                                                            const content::ContentId& id) noexcept
{
  const auto* definition = resolved.find(id);
  if (definition == nullptr)
    return nullptr;
  return std::get_if<content::CampaignFlagDefinition>(definition);
}

core::Status validate_stage_transition_targets(const content::ResolvedContent& resolved,
                                               const content::CampaignStageDefinition& stage,
                                               const content::ContentId& campaign_id)
{
  for (const content::CampaignTransition& transition : stage.transitions)
  {
    const std::string transition_context = "Stage '" + stage.id.canonical() + "' input '" + transition.input + "'";
    if (!transition.target.structurally_valid())
      return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                       "': " + transition_context +
                                                                       " has a structurally invalid target reference");
    const std::string_view target_family = transition.target.target.family().value();
    if (target_family != content::kCampaignStageFamily && target_family != content::kCampaignOutcomeFamily)
      return invalid_campaign("content.invalid_campaign_definition",
                              "Campaign '" + campaign_id.canonical() + "': " + transition_context +
                                " targets unsupported family '" + std::string(target_family) + "'");
    if (transition.target.expected_family.value() != target_family)
      return invalid_campaign("content.invalid_campaign_definition",
                              "Campaign '" + campaign_id.canonical() + "': " + transition_context +
                                " target reference family does not match target identity family");
    const auto* transition_target = resolved.find(transition.target.target);
    if (transition_target == nullptr)
      return invalid_campaign("content.invalid_campaign_definition",
                              "Campaign '" + campaign_id.canonical() + "': " + transition_context + " target '" +
                                transition.target.target.canonical() + "' is missing or unavailable");
    if (target_family == content::kCampaignStageFamily &&
        std::get_if<content::CampaignStageDefinition>(transition_target) == nullptr)
      return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                       "': " + transition_context +
                                                                       " target is not an active campaign stage");
    if (target_family == content::kCampaignOutcomeFamily &&
        std::get_if<content::CampaignOutcomeDefinition>(transition_target) == nullptr)
      return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                       "': " + transition_context +
                                                                       " target is not an active campaign outcome");

    for (const content::CampaignCondition& condition : transition.conditions)
    {
      const std::string_view expected = family_for(condition.kind);
      const std::string condition_context = transition_context + " condition '" + std::string(expected) + "'";
      if (auto status = check_reference_family(condition.target, expected, condition_context); !status.is_ok())
      {
        const auto& diagnostics = status.diagnostics();
        if (diagnostics.empty())
          return status;
        return invalid_campaign(diagnostics.front().code,
                                "Campaign '" + campaign_id.canonical() + "': " + diagnostics.front().message);
      }
      const auto* condition_target = resolved.find(condition.target.target);
      if (condition_target == nullptr)
        return invalid_campaign("content.invalid_campaign_definition",
                                "Campaign '" + campaign_id.canonical() + "': " + condition_context + " target '" +
                                  condition.target.target.canonical() + "' is missing or unavailable");
      if (expected == content::kCampaignCounterFamily &&
          std::get_if<content::CampaignCounterDefinition>(condition_target) == nullptr)
        return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                         "': " + condition_context +
                                                                         " target is not an active campaign counter");
      if (expected == content::kCampaignFlagFamily)
      {
        if (std::get_if<content::CampaignFlagDefinition>(condition_target) == nullptr)
          return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                           "': " + condition_context +
                                                                           " target is not an active campaign flag");
        if (condition.value != 0 && condition.value != 1)
          return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                           "': " + condition_context +
                                                                           " flag comparison value must be 0 or 1");
      }
    }

    for (const content::CampaignEffect& effect : transition.effects)
    {
      const std::string_view expected = family_for(effect.kind);
      const std::string effect_context = transition_context + " effect '" + std::string(expected) + "'";
      if (auto status = check_reference_family(effect.target, expected, effect_context); !status.is_ok())
      {
        const auto& diagnostics = status.diagnostics();
        if (diagnostics.empty())
          return status;
        return invalid_campaign(diagnostics.front().code,
                                "Campaign '" + campaign_id.canonical() + "': " + diagnostics.front().message);
      }
      const auto* effect_target = resolved.find(effect.target.target);
      if (effect_target == nullptr)
        return invalid_campaign("content.invalid_campaign_definition",
                                "Campaign '" + campaign_id.canonical() + "': " + effect_context + " target '" +
                                  effect.target.target.canonical() + "' is missing or unavailable");
      if (expected == content::kCampaignCounterFamily)
      {
        const auto* counter = std::get_if<content::CampaignCounterDefinition>(effect_target);
        if (counter == nullptr)
          return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                           "': " + effect_context +
                                                                           " target is not an active campaign counter");
        if (effect.kind == content::CampaignEffectKind::counter_set &&
            (effect.value < counter->minimum || effect.value > counter->maximum))
          return invalid_campaign("content.invalid_campaign_definition",
                                  "Campaign '" + campaign_id.canonical() + "': " + effect_context +
                                    " value is outside the target counter range");
      }
      else
      {
        if (std::get_if<content::CampaignFlagDefinition>(effect_target) == nullptr)
          return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                           "': " + effect_context +
                                                                           " target is not an active campaign flag");
        if (effect.value != 0 && effect.value != 1)
          return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                           "': " + effect_context +
                                                                           " flag value must be 0 or 1");
      }
    }
  }
  return core::Status::ok();
}

core::Status validate_session_content(const content::ResolvedContent& resolved, const content::ContentId& campaign_id,
                                      const content::CampaignDefinition& campaign,
                                      const content::CampaignBootstrapDefinition*& bootstrap_out)
{
  auto status = contextualize(content::validate_campaign_definition_payload(campaign.label, campaign.description,
                                                                            campaign.profile_name,
                                                                            campaign.root_packages, campaign.bootstrap),
                              campaign_id);
  if (!status.is_ok())
    return status;
  if (resolved.profile_name() != campaign.profile_name)
    return invalid_campaign("content.campaign_profile_mismatch",
                            "Campaign '" + campaign_id.canonical() + "' selects profile '" + campaign.profile_name +
                              "' but resolved content uses profile '" + resolved.profile_name() + "'");
  for (const content::PackageId& root : campaign.root_packages)
  {
    const auto& packages = resolved.packages();
    const bool selected =
      std::any_of(packages.begin(), packages.end(),
                  [&root](const content::ResolvedPackageRecord& record) { return record.id == root; });
    if (!selected)
      return invalid_campaign("content.invalid_campaign_definition", "Campaign '" + campaign_id.canonical() +
                                                                       "' root package '" + root.value() +
                                                                       "' is not selected in resolved content");
  }

  for (const content::ResolvedDefinition& record : resolved.definitions())
  {
    if (const auto* counter = std::get_if<content::CampaignCounterDefinition>(&record.definition))
    {
      status = contextualize(content::validate_campaign_counter_payload(counter->label, counter->minimum,
                                                                        counter->maximum, counter->initial_value),
                             campaign_id);
      if (!status.is_ok())
        return status;
    }
    else if (const auto* flag = std::get_if<content::CampaignFlagDefinition>(&record.definition))
    {
      status = contextualize(content::validate_campaign_flag_payload(flag->label), campaign_id);
      if (!status.is_ok())
        return status;
    }
    else if (const auto* stage = std::get_if<content::CampaignStageDefinition>(&record.definition))
    {
      status = contextualize(
        content::validate_campaign_stage_payload(stage->label, stage->description, stage->transitions), campaign_id);
      if (!status.is_ok())
        return status;
      status = validate_stage_transition_targets(resolved, *stage, campaign_id);
      if (!status.is_ok())
        return status;
    }
    else if (const auto* outcome = std::get_if<content::CampaignOutcomeDefinition>(&record.definition))
    {
      status =
        contextualize(content::validate_campaign_outcome_payload(outcome->label, outcome->description), campaign_id);
      if (!status.is_ok())
        return status;
    }
  }

  status = check_reference_family(campaign.bootstrap, content::kCampaignBootstrapFamily,
                                  "Campaign '" + campaign_id.canonical() + "' bootstrap reference");
  if (!status.is_ok())
  {
    const auto& diagnostics = status.diagnostics();
    if (diagnostics.empty())
      return status;
    return invalid_campaign(diagnostics.front().code,
                            "Campaign '" + campaign_id.canonical() + "': " + diagnostics.front().message);
  }
  const auto* bootstrap_definition = resolved.find(campaign.bootstrap.target);
  const auto* bootstrap =
    bootstrap_definition == nullptr ? nullptr : std::get_if<content::CampaignBootstrapDefinition>(bootstrap_definition);
  if (bootstrap == nullptr)
    return invalid_campaign("content.invalid_campaign_definition",
                            "Campaign '" + campaign_id.canonical() + "' bootstrap '" +
                              campaign.bootstrap.target.canonical() + "' is missing or not an active bootstrap");
  status = contextualize(content::validate_campaign_bootstrap_payload(
                           bootstrap->label, bootstrap->initial_stage, bootstrap->initial_counters,
                           bootstrap->initial_flags, {}, bootstrap->field_world, bootstrap->presentation),
                         campaign_id);
  if (!status.is_ok())
    return status;

  if (auto reference_status = check_reference_family(bootstrap->initial_stage, content::kCampaignStageFamily,
                                                     "Campaign '" + campaign_id.canonical() + "' bootstrap stage");
      !reference_status.is_ok())
  {
    const auto& diagnostics = reference_status.diagnostics();
    if (diagnostics.empty())
      return reference_status;
    return invalid_campaign(diagnostics.front().code,
                            "Campaign '" + campaign_id.canonical() + "': " + diagnostics.front().message);
  }
  const auto* initial_stage = resolved.find(bootstrap->initial_stage.target);
  if (initial_stage == nullptr || std::get_if<content::CampaignStageDefinition>(initial_stage) == nullptr)
    return invalid_campaign("content.invalid_campaign_definition",
                            "Campaign '" + campaign_id.canonical() + "' initial stage '" +
                              bootstrap->initial_stage.target.canonical() + "' is missing or not an active stage");

  for (std::size_t index = 0; index < bootstrap->initial_counters.size(); ++index)
  {
    const content::CampaignCounterInitial& entry = bootstrap->initial_counters[index];
    const std::string entry_context =
      "Campaign '" + campaign_id.canonical() + "' bootstrap initial counter '" + entry.counter.target.canonical() + "'";
    if (auto entry_status = check_reference_family(entry.counter, content::kCampaignCounterFamily, entry_context);
        !entry_status.is_ok())
    {
      const auto& diagnostics = entry_status.diagnostics();
      if (diagnostics.empty())
        return entry_status;
      return invalid_campaign(diagnostics.front().code, entry_context + ": " + diagnostics.front().message);
    }
    for (std::size_t previous = 0; previous < index; ++previous)
      if (bootstrap->initial_counters[previous].counter.target == entry.counter.target)
        return invalid_campaign("content.invalid_campaign_definition", entry_context + " is duplicated");
    const auto* counter = find_counter_definition(resolved, entry.counter.target);
    if (counter == nullptr)
      return invalid_campaign("content.invalid_campaign_definition",
                              entry_context + " is missing or not an active counter");
    if (entry.value < counter->minimum || entry.value > counter->maximum)
      return invalid_campaign("content.invalid_campaign_definition",
                              entry_context + " value " + std::to_string(entry.value) +
                                " is outside the declared range [" + std::to_string(counter->minimum) + ", " +
                                std::to_string(counter->maximum) + "]");
  }

  for (std::size_t index = 0; index < bootstrap->initial_flags.size(); ++index)
  {
    const content::CampaignFlagInitial& entry = bootstrap->initial_flags[index];
    const std::string entry_context =
      "Campaign '" + campaign_id.canonical() + "' bootstrap initial flag '" + entry.flag.target.canonical() + "'";
    if (auto entry_status = check_reference_family(entry.flag, content::kCampaignFlagFamily, entry_context);
        !entry_status.is_ok())
    {
      const auto& diagnostics = entry_status.diagnostics();
      if (diagnostics.empty())
        return entry_status;
      return invalid_campaign(diagnostics.front().code, entry_context + ": " + diagnostics.front().message);
    }
    for (std::size_t previous = 0; previous < index; ++previous)
      if (bootstrap->initial_flags[previous].flag.target == entry.flag.target)
        return invalid_campaign("content.invalid_campaign_definition", entry_context + " is duplicated");
    if (find_flag_definition(resolved, entry.flag.target) == nullptr)
      return invalid_campaign("content.invalid_campaign_definition",
                              entry_context + " is missing or not an active flag");
  }

  bootstrap_out = bootstrap;
  return core::Status::ok();
}

} // namespace

const char* to_string(CampaignLifecycle lifecycle) noexcept
{
  switch (lifecycle)
  {
    case CampaignLifecycle::active:
      return "active";
    case CampaignLifecycle::paused:
      return "paused";
    case CampaignLifecycle::completed:
      return "completed";
    case CampaignLifecycle::terminated:
      return "terminated";
  }
  return "active";
}

CampaignSession::CampaignSession(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                 content::ContentId campaign_id, std::string content_revision, std::uint64_t seed,
                                 content::ContentId current_stage, std::vector<CampaignStateCounter> counters,
                                 std::vector<CampaignStateFlag> flags)
    : content_(std::move(resolved_content))
    , campaign_id_(std::move(campaign_id))
    , content_revision_(std::move(content_revision))
    , seed_(seed)
    , current_stage_(std::move(current_stage))
    , counters_(std::move(counters))
    , flags_(std::move(flags))
{
}

CampaignSession::~CampaignSession() = default;

core::Status CampaignSession::create(std::shared_ptr<const content::ResolvedContent> resolved_content,
                                     const content::ContentId& campaign_id, std::uint64_t seed,
                                     std::unique_ptr<CampaignSession>& out, CampaignOptions options)
{
  if (resolved_content == nullptr)
    return invalid_campaign("content.missing", "Campaign session requires resolved content");
  if (resolved_content->revision().empty())
    return invalid_campaign("content.empty_revision", "Resolved content has an empty semantic revision");
  if (!campaign_id.valid() || campaign_id.family().value() != content::kCampaignDefinitionFamily)
    return invalid_campaign("content.invalid_identity", "Campaign identity '" + campaign_id.canonical() +
                                                          "' must be a valid 'campaign.definition'");
  const auto* campaign_definition = resolved_content->find(campaign_id);
  const auto* campaign =
    campaign_definition == nullptr ? nullptr : std::get_if<content::CampaignDefinition>(campaign_definition);
  if (campaign == nullptr)
    return invalid_campaign("content.missing_campaign", "Campaign definition '" + campaign_id.canonical() +
                                                          "' is missing, unavailable or not a campaign definition");
  if (campaign->id != campaign_id)
    return invalid_campaign("content.missing_campaign", "Campaign definition identity '" + campaign->id.canonical() +
                                                          "' does not match requested campaign '" +
                                                          campaign_id.canonical() + "'");

  const content::CampaignBootstrapDefinition* bootstrap = nullptr;
  if (auto status = validate_session_content(*resolved_content, campaign_id, *campaign, bootstrap); !status.is_ok())
    return status;
  if (bootstrap->field_world.has_value())
  {
    if (auto status = check_reference_family(*bootstrap->field_world, content::kFieldWorldFamily,
                                             "Campaign '" + campaign_id.canonical() + "' bootstrap field world");
        !status.is_ok())
      return contextualize(status, campaign_id);
    const content::ContentDefinition* field_definition = resolved_content->find(bootstrap->field_world->target);
    const auto* field_world =
      field_definition == nullptr ? nullptr : std::get_if<content::FieldWorldDefinition>(field_definition);
    if (field_world == nullptr)
      return invalid_campaign("content.invalid_campaign_definition",
                              "Campaign '" + campaign_id.canonical() + "' bootstrap field world '" +
                                bootstrap->field_world->target.canonical() +
                                "' is missing, unavailable or not a field world");
    if (auto status = contextualize(content::validate_field_world_payload(*field_world), campaign_id); !status.is_ok())
      return status;
  }
  if (bootstrap->presentation.has_value())
  {
    if (auto status = check_reference_family(*bootstrap->presentation, content::kPresentationShowFamily,
                                             "Campaign '" + campaign_id.canonical() + "' bootstrap presentation");
        !status.is_ok())
      return contextualize(status, campaign_id);
    const content::ContentDefinition* show_definition = resolved_content->find(bootstrap->presentation->target);
    const auto* show =
      show_definition == nullptr ? nullptr : std::get_if<content::PresentationShowDefinition>(show_definition);
    if (show == nullptr)
      return invalid_campaign("content.invalid_campaign_definition",
                              "Campaign '" + campaign_id.canonical() + "' bootstrap presentation '" +
                                bootstrap->presentation->target.canonical() +
                                "' is missing, unavailable or not a presentation show");
    if (auto status = contextualize(content::validate_presentation_show_payload(*show), campaign_id); !status.is_ok())
      return status;
    if (options.presentation_provider == nullptr)
      return invalid_campaign("presentation.provider_required",
                              "Campaign '" + campaign_id.canonical() +
                                "' binds a presentation show and requires an explicit presentation provider");
  }

  std::vector<CampaignStateCounter> counters;
  std::vector<CampaignStateFlag> flags;
  for (const content::ResolvedDefinition& record : resolved_content->definitions())
    if (const auto* counter = std::get_if<content::CampaignCounterDefinition>(&record.definition))
      counters.push_back(CampaignStateCounter{counter->id, counter->initial_value});
    else if (const auto* flag = std::get_if<content::CampaignFlagDefinition>(&record.definition))
      flags.push_back(CampaignStateFlag{flag->id, false});
  for (const content::CampaignCounterInitial& entry : bootstrap->initial_counters)
  {
    CampaignStateCounter* state = find_counter(counters, entry.counter.target);
    if (state == nullptr)
      return invalid_state("Campaign '" + campaign_id.canonical() + "' initial counter '" +
                           entry.counter.target.canonical() + "' has no state entry");
    state->value = entry.value;
  }
  for (const content::CampaignFlagInitial& entry : bootstrap->initial_flags)
  {
    CampaignStateFlag* state = find_flag(flags, entry.flag.target);
    if (state == nullptr)
      return invalid_state("Campaign '" + campaign_id.canonical() + "' initial flag '" + entry.flag.target.canonical() +
                           "' has no state entry");
    state->value = entry.value;
  }

  auto session = std::unique_ptr<CampaignSession>(
    new CampaignSession(resolved_content, campaign_id, resolved_content->revision(), seed,
                        bootstrap->initial_stage.target, std::move(counters), std::move(flags)));
  if (auto status = session->simulation_.add_rng_stream(std::string(kCampaignStream), seed); !status.is_ok())
    return status;
  if (auto status =
        session->simulation_.configure_trace(sim::TraceOptions{options.enable_trace, options.max_trace_events});
      !status.is_ok())
    return status;
  CampaignSession* const raw_session = session.get();
  if (auto status = session->simulation_.register_system(sim::SimulationPhase::simulate, "campaign-progression",
                                                         [raw_session](sim::SimulationContext& context)
                                                         { return raw_session->run_progression_system(context); });
      !status.is_ok())
    return status;
  if (bootstrap->field_world.has_value())
  {
    if (auto status = field::FieldRuntime::create(*resolved_content, bootstrap->field_world->target,
                                                  session->simulation_, session->field_runtime_);
        !status.is_ok())
      return status;
  }
  session->presentation_limits_ = options.presentation_limits;
  if (bootstrap->presentation.has_value())
  {
    presentation::PresentationOptions presentation_options;
    presentation_options.locale = options.presentation_locale;
    presentation_options.limits = options.presentation_limits;
    if (auto status = presentation::PresentationSession::create(resolved_content, bootstrap->presentation->target,
                                                                *options.presentation_provider, presentation_options,
                                                                session->presentation_session_);
        !status.is_ok())
      return status;
  }
  const bool has_event_definitions =
    std::any_of(resolved_content->definitions().begin(), resolved_content->definitions().end(),
                [](const content::ResolvedDefinition& record)
                { return std::holds_alternative<content::EventDefinition>(record.definition); });
  if (has_event_definitions)
  {
    scripting::HostCallbacks callbacks;
    callbacks.context = raw_session;
    callbacks.read_counter = &CampaignSession::read_counter_callback;
    callbacks.read_flag = &CampaignSession::read_flag_callback;
    callbacks.write_counter = &CampaignSession::write_counter_callback;
    callbacks.write_flag = &CampaignSession::write_flag_callback;
    callbacks.actor_info = &CampaignSession::actor_info_callback;
    callbacks.presentation_emit = &CampaignSession::presentation_emit_callback;
    if (session->field_runtime_ != nullptr)
    {
      callbacks.field_place = &CampaignSession::field_place_callback;
      callbacks.field_leader = &CampaignSession::field_leader_callback;
      callbacks.field_object_solid = &CampaignSession::field_object_solid_callback;
      callbacks.field_object_present = &CampaignSession::field_object_present_callback;
      callbacks.field_actor_present = &CampaignSession::field_actor_present_callback;
      callbacks.field_set_object_solid = &CampaignSession::field_set_object_solid_callback;
    }
    if (auto status = scripting::EventRuntime::create(*resolved_content, session->simulation_, options.script_sources,
                                                      options.script_grants, options.execution_limits, callbacks,
                                                      session->event_runtime_);
        !status.is_ok())
      return status;
  }
  if (auto status = session->simulation_.initialize(resolved_content, 0); !status.is_ok())
    return status;
  if (session->field_runtime_ != nullptr)
    if (auto status = session->field_runtime_->populate_initial_scene(); !status.is_ok())
      return status;
  if (auto status = session->refresh_presentation(); !status.is_ok())
    return status;
  out = std::move(session);
  return core::Status::ok();
}

CampaignLifecycle CampaignSession::lifecycle() const noexcept
{
  return lifecycle_;
}

const content::ContentId& CampaignSession::campaign_id() const noexcept
{
  return campaign_id_;
}

const content::ResolvedContent* CampaignSession::resolved_content() const noexcept
{
  return content_.get();
}

const std::string& CampaignSession::content_revision() const noexcept
{
  return content_revision_;
}

std::uint64_t CampaignSession::seed() const noexcept
{
  return seed_;
}

const content::ContentId& CampaignSession::current_stage() const noexcept
{
  return current_stage_;
}

const std::optional<content::ContentId>& CampaignSession::outcome() const noexcept
{
  return outcome_;
}

std::optional<bool> CampaignSession::outcome_success() const noexcept
{
  return outcome_success_;
}

std::uint64_t CampaignSession::transition_count() const noexcept
{
  return transition_count_;
}

core::Status CampaignSession::counter(const content::ContentId& id, std::int64_t& out) const
{
  const CampaignStateCounter* state = find_counter(counters_, id);
  if (state == nullptr)
    return invalid_campaign("campaign.unknown_counter",
                            "Campaign '" + campaign_id_.canonical() + "' has no counter '" + id.canonical() + "'");
  out = state->value;
  return core::Status::ok();
}

core::Status CampaignSession::flag(const content::ContentId& id, bool& out) const
{
  const CampaignStateFlag* state = find_flag(flags_, id);
  if (state == nullptr)
    return invalid_campaign("campaign.unknown_flag",
                            "Campaign '" + campaign_id_.canonical() + "' has no flag '" + id.canonical() + "'");
  out = state->value;
  return core::Status::ok();
}

const std::vector<CampaignStateCounter>& CampaignSession::counters() const noexcept
{
  return counters_;
}

const std::vector<CampaignStateFlag>& CampaignSession::flags() const noexcept
{
  return flags_;
}

core::Status CampaignSession::create_actor(std::uint64_t tag, std::int64_t value, sim::EntityId& out)
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  sim::EntityId actor;
  if (auto status = simulation_.create_entity(actor); !status.is_ok())
    return status;
  if (auto status = simulation_.set_entity_payload(actor, sim::EntityPayload{tag, value}); !status.is_ok())
  {
    (void)simulation_.destroy_entity(actor);
    return status;
  }
  out = actor;
  return core::Status::ok();
}

core::Status CampaignSession::destroy_actor(sim::EntityId actor)
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (auto status = simulation_.destroy_entity(actor); !status.is_ok())
    return status;
  if (event_runtime_ != nullptr)
    (void)event_runtime_->invalidate_actor(actor);
  return core::Status::ok();
}

core::Status CampaignSession::submit_event(std::string_view trigger, std::optional<sim::EntityId> actor,
                                           scripting::ContextId* out)
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (event_runtime_ == nullptr)
    return refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active event definitions");
  scripting::ContextId id = 0;
  if (auto status = event_runtime_->submit(trigger, actor, id); !status.is_ok())
    return status;
  if (out != nullptr)
    *out = id;
  return core::Status::ok();
}

const field::FieldRuntime* CampaignSession::field_runtime() const noexcept
{
  return field_runtime_.get();
}

core::Status CampaignSession::field_command_refusal() const
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (auto status = battle_handover_refusal(); !status.is_ok())
    return status;
  if (field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active field world");
  return core::Status::ok();
}

core::Status CampaignSession::battle_handover_refusal() const
{
  if (active_handover_.has_value())
    return refused("campaign.battle_active", "Campaign '" + campaign_id_.canonical() +
                                               "' has an active battle handover '" + active_handover_->token + "'");
  return core::Status::ok();
}

core::Status CampaignSession::begin_battle_handover(const content::ContentId& provider,
                                                    const content::ContentId& encounter, std::uint64_t seed,
                                                    battle::FieldBattleHandover& out)
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (active_handover_.has_value())
    return refused("campaign.battle_active",
                   "Campaign '" + campaign_id_.canonical() + "' already has an active battle handover");
  if (field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active field world");
  const content::ContentDefinition* definition = content_->find(provider);
  const auto* profile = definition == nullptr ? nullptr : std::get_if<content::BattleProfileDefinition>(definition);
  if (profile == nullptr)
    return refused("campaign.battle_provider_missing", "Battle provider '" + provider.canonical() + "' is unavailable");
  bool encounter_found = false;
  for (const auto& entry : profile->encounters)
    encounter_found = encounter_found || entry.id == encounter;
  if (!encounter_found)
    return refused("campaign.battle_encounter_missing", "Encounter '" + encounter.canonical() +
                                                          "' is not declared by provider '" + provider.canonical() +
                                                          "'");
  field::FieldSnapshot field_snapshot;
  if (auto status = field_runtime_->capture_snapshot(field_snapshot); !status.is_ok())
    return status;
  battle::FieldBattleHandover handover;
  handover.token = "handover:" + provider.canonical() + ":" + encounter.canonical() + ":" + std::to_string(seed);
  handover.provider = provider;
  handover.encounter = encounter;
  handover.seed = seed;
  handover.suspended_field_actors = field_snapshot.actors.size() + 1u;
  handover.field_command_pending = field_runtime_->command_pending();
  handover.field_interaction_pending = last_field_interaction_.accepted;
  active_handover_ = handover;
  out = handover;
  return core::Status::ok();
}

core::Status CampaignSession::cancel_battle_handover()
{
  if (!active_handover_.has_value())
    return refused("campaign.no_battle_handover",
                   "Campaign '" + campaign_id_.canonical() + "' has no active battle handover");
  active_handover_.reset();
  return core::Status::ok();
}

core::Status CampaignSession::apply_battle_outcome(const battle::BattleOutcome& outcome)
{
  if (lifecycle_ != CampaignLifecycle::active)
    return refused("campaign.not_active",
                   "Campaign '" + campaign_id_.canonical() + "' must be active to apply a battle outcome");
  for (const std::string& token : battle_state_.applied_outcomes)
    if (token == outcome.battle_token)
      return refused("campaign.battle_outcome_applied",
                     "Battle outcome token '" + outcome.battle_token + "' was already applied");
  battle::BattleCampaignState candidate = battle_state_;
  if (auto status = battle::apply_battle_outcome(*content_, outcome, candidate); !status.is_ok())
    return status;
  std::vector<CampaignStateCounter> next_counters = counters_;
  for (const auto& reward : outcome.rewards)
  {
    const content::ContentDefinition* definition = content_->find(reward.counter.target);
    const auto* counter_def =
      definition == nullptr ? nullptr : std::get_if<content::CampaignCounterDefinition>(definition);
    if (counter_def == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' reward references missing counter '" +
                           reward.counter.target.canonical() + "'");
    CampaignStateCounter* state = find_counter(next_counters, reward.counter.target);
    if (state == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' has no state for counter '" +
                           reward.counter.target.canonical() + "'");
    std::int64_t sum = 0;
    if (!core::checked_add_i64(state->value, reward.amount, sum))
      return invalid_campaign("campaign.counter_overflow", "Campaign '" + campaign_id_.canonical() + "' counter '" +
                                                             reward.counter.target.canonical() + "' overflows");
    if (sum < counter_def->minimum || sum > counter_def->maximum)
      return invalid_campaign("campaign.counter_out_of_range", "Campaign '" + campaign_id_.canonical() + "' counter '" +
                                                                 reward.counter.target.canonical() +
                                                                 "' is outside declared range");
    state->value = sum;
  }
  std::vector<CampaignStateFlag> next_flags = flags_;
  for (const auto& consequence : outcome.consequences)
  {
    const content::ContentDefinition* definition = content_->find(consequence.flag.target);
    const auto* flag_def = definition == nullptr ? nullptr : std::get_if<content::CampaignFlagDefinition>(definition);
    if (flag_def == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' consequence references missing flag '" +
                           consequence.flag.target.canonical() + "'");
    CampaignStateFlag* state = find_flag(next_flags, consequence.flag.target);
    if (state == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' has no state for flag '" +
                           consequence.flag.target.canonical() + "'");
    state->value = consequence.value;
  }
  counters_ = std::move(next_counters);
  flags_ = std::move(next_flags);
  battle_state_ = std::move(candidate);
  return core::Status::ok();
}

core::Status CampaignSession::finish_battle_handover(const battle::BattleOutcome& outcome)
{
  if (!active_handover_.has_value())
    return refused("campaign.no_battle_handover",
                   "Campaign '" + campaign_id_.canonical() + "' has no active battle handover");
  if (auto status = apply_battle_outcome(outcome); !status.is_ok())
    return status;
  active_handover_.reset();
  return refresh_presentation();
}

bool CampaignSession::battle_handover_active() const noexcept
{
  return active_handover_.has_value();
}

const std::optional<battle::FieldBattleHandover>& CampaignSession::battle_handover() const noexcept
{
  return active_handover_;
}

const battle::BattleCampaignState& CampaignSession::battle_campaign_state() const noexcept
{
  return battle_state_;
}

core::Status CampaignSession::evaluate_battle_presentation(const battle::BattleObservation& observation,
                                                           std::uint64_t logical_tick, std::string scene_key,
                                                           presentation::PresentationFrame* out)
{
  if (presentation_session_ == nullptr)
    return refused("campaign.presentation_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active presentation session");
  presentation::PresentationFrame frame;
  auto status = presentation_session_->evaluate(
    map_battle_presentation_observation(observation, logical_tick, std::move(scene_key)), logical_tick, frame);
  if (!status.is_ok())
    return status;
  if (out != nullptr)
    *out = std::move(frame);
  return core::Status::ok();
}

core::Status CampaignSession::prepare_field_move(content::FieldDirection direction)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  return field_runtime_->prepare_move(direction);
}

core::Status CampaignSession::prepare_field_handover(const field::FieldPlaceId& destination, std::int32_t x,
                                                     std::int32_t y)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  return field_runtime_->prepare_handover(destination, x, y);
}

core::Status CampaignSession::prepare_field_leave_actor(const field::FieldActorId& actor)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  return field_runtime_->prepare_leave_actor(actor);
}

core::Status CampaignSession::prepare_field_leave_object(const field::FieldObjectId& object)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  return field_runtime_->prepare_leave_object(object);
}

core::Status CampaignSession::submit_field_interaction(bool actor_target, std::string_view name,
                                                       const content::ContentId& event_id, sim::EntityId target)
{
  if (event_runtime_ == nullptr)
    return refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active event definitions");
  if (field_runtime_->command_pending())
    return refused("field.command_pending", "A field command is already pending for the next tick");
  const content::ContentDefinition* event_definition = content_->find(event_id);
  const auto* event = event_definition == nullptr ? nullptr : std::get_if<content::EventDefinition>(event_definition);
  if (event == nullptr)
    return invalid_state("Campaign '" + campaign_id_.canonical() + "' interaction event '" + event_id.canonical() +
                         "' is unavailable");
  scripting::ContextId context = 0;
  if (auto status = event_runtime_->submit(event->trigger, target, context); !status.is_ok())
    return status;
  last_field_interaction_ = field::FieldInteractionOutcome{true, "accepted", context};
  field_runtime_->set_pending_interaction_observation(actor_target ? "actor" : "object", name, context);
  if (auto status = simulation_.advance_tick(); !status.is_ok())
  {
    field_runtime_->clear_pending_interaction_observation();
    return status;
  }
  return core::Status::ok();
}

core::Status CampaignSession::field_interact_actor(const field::FieldActorId& actor)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  content::ContentId event_id;
  sim::EntityId target;
  if (auto status = field_runtime_->actor_interaction(actor, event_id, target); !status.is_ok())
    return status;
  return submit_field_interaction(true, actor.value(), event_id, target);
}

core::Status CampaignSession::field_interact_object(const field::FieldObjectId& object)
{
  if (auto status = field_command_refusal(); !status.is_ok())
    return status;
  content::ContentId event_id;
  sim::EntityId target;
  if (auto status = field_runtime_->object_interaction(object, event_id, target); !status.is_ok())
    return status;
  return submit_field_interaction(false, object.value(), event_id, target);
}

const field::FieldInteractionOutcome& CampaignSession::last_field_interaction_outcome() const noexcept
{
  return last_field_interaction_;
}

core::Status CampaignSession::advance()
{
  if (auto status = battle_handover_refusal(); !status.is_ok())
    return status;
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (auto status = simulation_.advance_tick(); !status.is_ok())
    return status;
  return refresh_presentation();
}

std::vector<scripting::EventContextInfo> CampaignSession::event_contexts() const
{
  if (event_runtime_ == nullptr)
    return {};
  return event_runtime_->contexts();
}

std::optional<scripting::EventContextInfo> CampaignSession::event_context(scripting::ContextId id) const
{
  if (event_runtime_ == nullptr)
    return std::nullopt;
  return event_runtime_->context(id);
}

core::Status CampaignSession::cancel_event(scripting::ContextId id)
{
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed");
  if (event_runtime_ == nullptr)
    return refused("campaign.event_runtime_unavailable",
                   "Campaign '" + campaign_id_.canonical() + "' has no active event definitions");
  return event_runtime_->cancel(id);
}

const scripting::EventRuntime* CampaignSession::event_runtime() const noexcept
{
  return event_runtime_.get();
}

const presentation::PresentationSession* CampaignSession::presentation_session() const noexcept
{
  return presentation_session_.get();
}

const std::optional<presentation::PresentationFrame>& CampaignSession::last_presentation_frame() const noexcept
{
  return last_presentation_frame_;
}

core::Status CampaignSession::pause()
{
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.already_paused", "Campaign '" + campaign_id_.canonical() + "' is already paused");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed and cannot pause");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is terminated and cannot pause");
  if (auto status = simulation_.pause(); !status.is_ok())
    return status;
  lifecycle_ = CampaignLifecycle::paused;
  return core::Status::ok();
}

core::Status CampaignSession::resume()
{
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() + "' is completed and cannot resume");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated",
                   "Campaign '" + campaign_id_.canonical() + "' is terminated and cannot resume");
  if (lifecycle_ != CampaignLifecycle::paused)
    return refused("campaign.not_paused", "Campaign '" + campaign_id_.canonical() + "' is not paused");
  if (auto status = simulation_.resume(); !status.is_ok())
    return status;
  lifecycle_ = CampaignLifecycle::active;
  return core::Status::ok();
}

core::Status CampaignSession::terminate()
{
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed",
                   "Campaign '" + campaign_id_.canonical() + "' is completed and cannot terminate");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() + "' is already terminated");
  if (presentation_session_ != nullptr)
    if (auto status = presentation_session_->retire(); !status.is_ok())
      return status;
  if (auto status = simulation_.shutdown(); !status.is_ok())
    return status;
  if (event_runtime_ != nullptr)
    (void)event_runtime_->invalidate_all("session.terminated", "Campaign session terminated");
  pending_.reset();
  lifecycle_ = CampaignLifecycle::terminated;
  return core::Status::ok();
}

core::Status CampaignSession::submit_input(std::string_view input)
{
  if (auto status = battle_handover_refusal(); !status.is_ok())
    return status;
  if (lifecycle_ == CampaignLifecycle::paused)
    return refused("campaign.paused", "Campaign '" + campaign_id_.canonical() + "' is paused and refuses input '" +
                                        std::string(input) + "'");
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed", "Campaign '" + campaign_id_.canonical() +
                                           "' is completed and refuses input '" + std::string(input) + "'");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated", "Campaign '" + campaign_id_.canonical() +
                                            "' is terminated and refuses input '" + std::string(input) + "'");
  if (auto status = content::validate_campaign_input(input); !status.is_ok())
    return status;

  const auto* stage_definition = content_->find(current_stage_);
  const auto* stage =
    stage_definition == nullptr ? nullptr : std::get_if<content::CampaignStageDefinition>(stage_definition);
  if (stage == nullptr)
    return invalid_state("Campaign '" + campaign_id_.canonical() + "' current stage '" + current_stage_.canonical() +
                         "' is missing or not an active stage");

  const content::CampaignTransition* transition = nullptr;
  for (const content::CampaignTransition& candidate : stage->transitions)
  {
    if (candidate.input == input)
    {
      transition = &candidate;
      break;
    }
  }
  if (transition == nullptr)
    return refused("campaign.unknown_input", "Campaign '" + campaign_id_.canonical() + "' stage '" +
                                               current_stage_.canonical() + "' has no transition for input '" +
                                               std::string(input) + "'");

  for (const content::CampaignCondition& condition : transition->conditions)
  {
    if (condition.kind == content::CampaignConditionKind::flag_equals)
    {
      const CampaignStateFlag* state = find_flag(flags_, condition.target.target);
      if (state == nullptr)
        return invalid_state("Campaign '" + campaign_id_.canonical() + "' condition references missing flag state '" +
                             condition.target.target.canonical() + "'");
      if (condition.value != 0 && condition.value != 1)
        return invalid_state("Campaign '" + campaign_id_.canonical() + "' condition has invalid flag value");
      const bool expected = condition.value == 1;
      if (state->value != expected)
        return refused("campaign.condition_unmet",
                       "Campaign '" + campaign_id_.canonical() + "' stage '" + current_stage_.canonical() +
                         "' input '" + std::string(input) + "' requires flag '" + condition.target.target.canonical() +
                         "' to be " + (expected ? "1" : "0") + " but it is " + (state->value ? "1" : "0"));
      continue;
    }
    const CampaignStateCounter* state = find_counter(counters_, condition.target.target);
    if (state == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' condition references missing counter state '" +
                           condition.target.target.canonical() + "'");
    bool holds = false;
    switch (condition.kind)
    {
      case content::CampaignConditionKind::counter_at_least:
        holds = state->value >= condition.value;
        break;
      case content::CampaignConditionKind::counter_at_most:
        holds = state->value <= condition.value;
        break;
      case content::CampaignConditionKind::counter_equals:
        holds = state->value == condition.value;
        break;
      case content::CampaignConditionKind::flag_equals:
        break;
    }
    if (!holds)
      return refused("campaign.condition_unmet",
                     "Campaign '" + campaign_id_.canonical() + "' stage '" + current_stage_.canonical() + "' input '" +
                       std::string(input) + "' requires counter '" + condition.target.target.canonical() + "' " +
                       content::to_string(condition.kind) + " " + std::to_string(condition.value) + " but it is " +
                       std::to_string(state->value));
  }

  std::vector<CampaignStateCounter> next_counters = counters_;
  std::vector<CampaignStateFlag> next_flags = flags_;
  for (const content::CampaignEffect& effect : transition->effects)
  {
    if (effect.kind == content::CampaignEffectKind::flag_set)
    {
      CampaignStateFlag* state = find_flag(next_flags, effect.target.target);
      if (state == nullptr || find_flag_definition(*content_, effect.target.target) == nullptr)
        return invalid_state("Campaign '" + campaign_id_.canonical() + "' effect references missing flag '" +
                             effect.target.target.canonical() + "'");
      if (effect.value != 0 && effect.value != 1)
        return invalid_state("Campaign '" + campaign_id_.canonical() + "' effect has invalid flag value");
      state->value = effect.value == 1;
      continue;
    }
    CampaignStateCounter* state = find_counter(next_counters, effect.target.target);
    const auto* definition = find_counter_definition(*content_, effect.target.target);
    if (state == nullptr || definition == nullptr)
      return invalid_state("Campaign '" + campaign_id_.canonical() + "' effect references missing counter '" +
                           effect.target.target.canonical() + "'");
    std::int64_t next_value = effect.value;
    if (effect.kind == content::CampaignEffectKind::counter_add)
    {
      if (!core::checked_add_i64(state->value, effect.value, next_value))
        return invalid_campaign("campaign.counter_out_of_range",
                                "Campaign '" + campaign_id_.canonical() + "' counter '" +
                                  effect.target.target.canonical() + "' arithmetic overflow adding " +
                                  std::to_string(effect.value) + " to " + std::to_string(state->value));
    }
    if (next_value < definition->minimum || next_value > definition->maximum)
      return invalid_campaign("campaign.counter_out_of_range",
                              "Campaign '" + campaign_id_.canonical() + "' counter '" +
                                effect.target.target.canonical() + "' value " + std::to_string(next_value) +
                                " is outside declared range [" + std::to_string(definition->minimum) + ", " +
                                std::to_string(definition->maximum) + "]");
    state->value = next_value;
  }

  const content::ContentId target_id = transition->target.target;
  const auto* target_definition = content_->find(target_id);
  if (target_definition == nullptr)
    return invalid_state("Campaign '" + campaign_id_.canonical() + "' transition target '" + target_id.canonical() +
                         "' is missing or unavailable");
  bool target_is_outcome = false;
  bool outcome_success = false;
  if (std::get_if<content::CampaignStageDefinition>(target_definition) != nullptr)
  {
    target_is_outcome = false;
  }
  else if (const auto* target_outcome = std::get_if<content::CampaignOutcomeDefinition>(target_definition))
  {
    target_is_outcome = true;
    outcome_success = target_outcome->success;
  }
  else
  {
    return invalid_state("Campaign '" + campaign_id_.canonical() + "' transition target '" + target_id.canonical() +
                         "' is neither a stage nor an outcome");
  }

  PendingTransition plan;
  plan.target = target_id;
  plan.target_is_outcome = target_is_outcome;
  plan.outcome_success = outcome_success;
  plan.next_counters = std::move(next_counters);
  plan.next_flags = std::move(next_flags);
  if (simulation_.trace_options().enabled)
    plan.trace_input.assign(input);
  pending_ = std::move(plan);

  auto status = simulation_.advance_tick();
  pending_.reset();
  if (!status.is_ok())
    return status;
  if (outcome_.has_value() && lifecycle_ == CampaignLifecycle::active)
  {
    lifecycle_ = CampaignLifecycle::completed;
    if (event_runtime_ != nullptr)
      (void)event_runtime_->invalidate_all("session.completed", "Campaign session completed");
  }
  return refresh_presentation();
}

core::Status CampaignSession::snapshot(CampaignSessionSnapshot& out) const
{
  if (auto status = battle_handover_refusal(); !status.is_ok())
    return status;
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated",
                   "Campaign '" + campaign_id_.canonical() + "' is terminated and cannot be snapshotted");
  if (event_runtime_ != nullptr || presentation_session_ != nullptr)
    return refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaign_id_.canonical() +
                     "' owns execution or presentation state that is not snapshotted");
  CampaignSessionSnapshot snapshot;
  snapshot.campaign_id = campaign_id_;
  snapshot.content_revision = content_revision_;
  snapshot.lifecycle = lifecycle_;
  snapshot.current_stage = current_stage_;
  snapshot.outcome = outcome_;
  snapshot.counters = counters_;
  snapshot.flags = flags_;
  snapshot.transition_count = transition_count_;
  if (auto status = simulation_.snapshot(snapshot.simulation); !status.is_ok())
    return status;
  if (field_runtime_ != nullptr)
  {
    field::FieldSnapshot field_snapshot;
    if (auto status = field_runtime_->capture_snapshot(field_snapshot); !status.is_ok())
      return status;
    snapshot.field = std::move(field_snapshot);
  }
  out = std::move(snapshot);
  return core::Status::ok();
}

core::Status CampaignSession::restore(const CampaignSessionSnapshot& snapshot)
{
  if (auto status = battle_handover_refusal(); !status.is_ok())
    return status;
  if (lifecycle_ == CampaignLifecycle::completed)
    return refused("campaign.completed",
                   "Campaign '" + campaign_id_.canonical() + "' is completed and cannot restore a snapshot");
  if (lifecycle_ == CampaignLifecycle::terminated)
    return refused("campaign.terminated",
                   "Campaign '" + campaign_id_.canonical() + "' is terminated and cannot restore a snapshot");
  if (event_runtime_ != nullptr || presentation_session_ != nullptr)
    return refused("campaign.execution_state_unsupported",
                   "Campaign '" + campaign_id_.canonical() +
                     "' owns execution or presentation state that cannot be restored");
  if (snapshot.campaign_id != campaign_id_)
    return invalid_campaign("campaign.snapshot_mismatch", "Snapshot campaign '" + snapshot.campaign_id.canonical() +
                                                            "' does not match session campaign '" +
                                                            campaign_id_.canonical() + "'");
  if (snapshot.content_revision != content_revision_ || snapshot.simulation.content_revision != content_revision_)
    return invalid_campaign("campaign.snapshot_mismatch",
                            "Snapshot content revision does not match session content revision '" + content_revision_ +
                              "'");
  if (snapshot.lifecycle != CampaignLifecycle::active && snapshot.lifecycle != CampaignLifecycle::paused)
    return invalid_campaign("campaign.invalid_snapshot", "Campaign '" + campaign_id_.canonical() +
                                                           "' snapshot lifecycle must be active or paused to restore");
  const auto* stage_definition = content_->find(snapshot.current_stage);
  if (stage_definition == nullptr || std::get_if<content::CampaignStageDefinition>(stage_definition) == nullptr)
    return invalid_campaign("campaign.invalid_snapshot", "Campaign '" + campaign_id_.canonical() +
                                                           "' snapshot stage '" + snapshot.current_stage.canonical() +
                                                           "' is not an active stage");
  if (snapshot.outcome.has_value())
    return invalid_campaign("campaign.invalid_snapshot",
                            "Campaign '" + campaign_id_.canonical() +
                              "' snapshot with a terminal outcome cannot be restored into a live session");
  if (snapshot.counters.size() != counters_.size() || snapshot.flags.size() != flags_.size())
    return invalid_campaign("campaign.invalid_snapshot",
                            "Campaign '" + campaign_id_.canonical() +
                              "' snapshot state collections do not match active campaign state definitions");
  for (std::size_t index = 0; index < snapshot.counters.size(); ++index)
  {
    if (snapshot.counters[index].id != counters_[index].id)
      return invalid_campaign("campaign.invalid_snapshot",
                              "Campaign '" + campaign_id_.canonical() +
                                "' snapshot counter identities do not match active counter definitions");
    const auto* definition = find_counter_definition(*content_, snapshot.counters[index].id);
    if (definition == nullptr || snapshot.counters[index].value < definition->minimum ||
        snapshot.counters[index].value > definition->maximum)
      return invalid_campaign("campaign.invalid_snapshot",
                              "Campaign '" + campaign_id_.canonical() + "' snapshot counter '" +
                                snapshot.counters[index].id.canonical() + "' is outside its declared range");
  }
  for (std::size_t index = 0; index < snapshot.flags.size(); ++index)
    if (snapshot.flags[index].id != flags_[index].id)
      return invalid_campaign("campaign.invalid_snapshot",
                              "Campaign '" + campaign_id_.canonical() +
                                "' snapshot flag identities do not match active flag definitions");
  if (field_runtime_ == nullptr)
  {
    if (snapshot.transition_count != snapshot.simulation.completed_ticks)
      return invalid_campaign("campaign.invalid_snapshot",
                              "Campaign '" + campaign_id_.canonical() +
                                "' snapshot transition count does not match simulation completed ticks");
  }
  else if (snapshot.transition_count > snapshot.simulation.completed_ticks)
  {
    return invalid_campaign("campaign.invalid_snapshot",
                            "Campaign '" + campaign_id_.canonical() +
                              "' snapshot transition count exceeds simulation completed ticks");
  }
  if (snapshot.simulation.paused != (snapshot.lifecycle == CampaignLifecycle::paused))
    return invalid_campaign("campaign.invalid_snapshot",
                            "Campaign '" + campaign_id_.canonical() +
                              "' snapshot lifecycle does not match simulation pause state");
  if (field_runtime_ != nullptr)
  {
    if (!snapshot.field.has_value())
      return invalid_campaign("campaign.invalid_snapshot",
                              "Campaign '" + campaign_id_.canonical() + "' snapshot is missing field world state");
    if (auto status = field_runtime_->validate_snapshot(*snapshot.field); !status.is_ok())
      return status;
    if (auto status = field_runtime_->validate_store_snapshot(*snapshot.field, snapshot.simulation.entities);
        !status.is_ok())
      return status;
  }
  else if (snapshot.field.has_value())
  {
    return invalid_campaign("campaign.invalid_snapshot",
                            "Campaign '" + campaign_id_.canonical() +
                              "' snapshot has field world state but the session has no field world");
  }

  if (auto status = simulation_.restore(snapshot.simulation); !status.is_ok())
    return status;
  lifecycle_ = snapshot.lifecycle;
  current_stage_ = snapshot.current_stage;
  outcome_.reset();
  outcome_success_.reset();
  counters_ = snapshot.counters;
  flags_ = snapshot.flags;
  transition_count_ = snapshot.transition_count;
  pending_.reset();
  last_field_interaction_ = field::FieldInteractionOutcome{};
  if (field_runtime_ != nullptr)
  {
    if (auto status = field_runtime_->restore_snapshot(*snapshot.field); !status.is_ok())
      return status;
  }
  return core::Status::ok();
}

std::uint64_t CampaignSession::semantic_fingerprint() const
{
  std::string text;
  text.reserve(256 + counters_.size() * 64 + flags_.size() * 64);
  text += "ct-campaign-state-v1\n";
  text += "campaign=" + campaign_id_.canonical() + "\n";
  text += "content_revision=" + content_revision_ + "\n";
  text += "seed=" + sim::hex_u64(seed_) + "\n";
  text += "lifecycle=" + std::string(to_string(lifecycle_)) + "\n";
  text += "stage=" + current_stage_.canonical() + "\n";
  if (outcome_.has_value() && outcome_success_.has_value())
  {
    text += "outcome=" + outcome_->canonical() + "\n";
    text += *outcome_success_ ? "outcome_success=1\n" : "outcome_success=0\n";
  }
  else
  {
    text += "outcome=none\n";
  }
  text += "transitions=" + std::to_string(transition_count_) + "\n";
  for (const CampaignStateCounter& entry : counters_)
    text += "counter=" + entry.id.canonical() + ":" + std::to_string(entry.value) + "\n";
  for (const CampaignStateFlag& entry : flags_)
    text += "flag=" + entry.id.canonical() + ":" + (entry.value ? "1" : "0") + "\n";
  if (event_runtime_ != nullptr)
  {
    text += "execution:\n";
    event_runtime_->append_semantic_text(text);
  }
  if (field_runtime_ != nullptr)
  {
    text += "field:\n";
    field_runtime_->append_semantic_text(text);
  }
  text += "simulation=" + sim::hex_u64(simulation_.state_fingerprint()) + "\n";
  return core::fnv1a64(text);
}

const sim::Simulation& CampaignSession::simulation() const noexcept
{
  return simulation_;
}

const sim::EntityStore& CampaignSession::entities() const noexcept
{
  return simulation_.entities();
}

const std::vector<sim::TraceEvent>& CampaignSession::trace() const noexcept
{
  return simulation_.trace();
}

std::string CampaignSession::trace_text() const
{
  return simulation_.trace_text();
}

std::uint64_t CampaignSession::trace_fingerprint() const
{
  return simulation_.trace_fingerprint();
}

core::Status CampaignSession::run_progression_system(sim::SimulationContext& context)
{
  if (!pending_.has_value())
    return core::Status::ok();
  const bool tracing = simulation_.trace_options().enabled;
  const content::ContentId source_stage = current_stage_;
  PendingTransition plan = std::move(*pending_);
  pending_.reset();

  sim::EntityId entity;
  if (auto status = context.entities().create(entity); !status.is_ok())
    return status;
  const std::uint64_t transition_number = transition_count_ + 1;
  if (auto status =
        context.entities().set_payload(entity, sim::EntityPayload{transition_number, plan.target_is_outcome ? 1 : 0});
      !status.is_ok())
    return status;

  if (!plan.target_is_outcome)
    current_stage_ = plan.target;
  else
  {
    outcome_ = plan.target;
    outcome_success_ = plan.outcome_success;
  }
  counters_ = std::move(plan.next_counters);
  flags_ = std::move(plan.next_flags);
  ++transition_count_;

  context.observe("campaign_transition", static_cast<std::int64_t>(transition_count_));
  if (tracing)
  {
    std::string label = "campaign_decision:";
    label += source_stage.canonical();
    label.push_back(':');
    label += plan.trace_input;
    label.push_back(':');
    label += plan.target.canonical();
    context.observe(label, plan.target_is_outcome ? 1 : 0);
    for (const CampaignStateCounter& entry : counters_)
    {
      std::string counter_label = "campaign_counter:";
      counter_label += entry.id.canonical();
      context.observe(counter_label, entry.value);
    }
    for (const CampaignStateFlag& entry : flags_)
    {
      std::string flag_label = "campaign_flag:";
      flag_label += entry.id.canonical();
      context.observe(flag_label, entry.value ? 1 : 0);
    }
    if (outcome_.has_value() && outcome_success_.has_value())
    {
      std::string outcome_label = "campaign_outcome:";
      outcome_label += outcome_->canonical();
      outcome_label += *outcome_success_ ? ":success" : ":failure";
      context.observe(outcome_label, *outcome_success_ ? 1 : 0);
    }
  }
  return core::Status::ok();
}

core::Status CampaignSession::read_counter_callback(void* context, const content::ContentId& id, std::int64_t& out)
{
  return static_cast<CampaignSession*>(context)->counter(id, out);
}

core::Status CampaignSession::read_flag_callback(void* context, const content::ContentId& id, bool& out)
{
  return static_cast<CampaignSession*>(context)->flag(id, out);
}

core::Status CampaignSession::write_counter_callback(void* context, const content::ContentId& id, std::int64_t value)
{
  return static_cast<CampaignSession*>(context)->write_script_counter(id, value);
}

core::Status CampaignSession::write_flag_callback(void* context, const content::ContentId& id, bool value)
{
  return static_cast<CampaignSession*>(context)->write_script_flag(id, value);
}

core::Status CampaignSession::actor_info_callback(void* context, sim::EntityId actor, sim::EntityPayload& payload,
                                                  bool& has_payload)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (!session->simulation_.entities().is_alive(actor))
    return invalid_campaign("actor.invalidated", "Actor handle is not a live entity of this session");
  has_payload = false;
  if (!session->simulation_.entities().has_payload(actor))
    return core::Status::ok();
  if (auto status = session->simulation_.entities().get_payload(actor, payload); !status.is_ok())
    return status;
  has_payload = true;
  return core::Status::ok();
}

core::Status CampaignSession::field_place_callback(void* context, std::string& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  out = session->field_runtime_->active_place_name();
  return core::Status::ok();
}

core::Status CampaignSession::field_leader_callback(void* context, std::int32_t& x, std::int32_t& y,
                                                    std::uint64_t& steps)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  content::FieldDirection facing = content::FieldDirection::south;
  return session->field_runtime_->leader_info(x, y, facing, steps);
}

core::Status CampaignSession::field_object_solid_callback(void* context, std::string_view object, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  return session->field_runtime_->object_solid(object, out);
}

core::Status CampaignSession::field_object_present_callback(void* context, std::string_view object, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  return session->field_runtime_->object_present(object, out);
}

core::Status CampaignSession::field_actor_present_callback(void* context, std::string_view actor, bool& out)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  return session->field_runtime_->actor_present(actor, out);
}

core::Status CampaignSession::field_set_object_solid_callback(void* context, std::string_view object, bool solid)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->field_runtime_ == nullptr)
    return refused("campaign.field_runtime_unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active field world");
  return session->field_runtime_->set_object_solid(object, solid);
}

core::Status CampaignSession::write_script_counter(const content::ContentId& id, std::int64_t value)
{
  CampaignStateCounter* state = find_counter(counters_, id);
  const auto* definition = find_counter_definition(*content_, id);
  if (state == nullptr || definition == nullptr)
    return invalid_campaign("campaign.unknown_counter",
                            "Campaign '" + campaign_id_.canonical() + "' has no counter '" + id.canonical() + "'");
  if (value < definition->minimum || value > definition->maximum)
    return invalid_campaign("campaign.counter_out_of_range",
                            "Campaign '" + campaign_id_.canonical() + "' counter '" + id.canonical() + "' value " +
                              std::to_string(value) + " is outside declared range [" +
                              std::to_string(definition->minimum) + ", " + std::to_string(definition->maximum) + "]");
  state->value = value;
  return core::Status::ok();
}

core::Status CampaignSession::refresh_presentation()
{
  if (presentation_session_ == nullptr)
    return core::Status::ok();
  presentation::PresentationObservation observation;
  observation.logical_tick = simulation_.current_tick();
  observation.stage = current_stage_.canonical();
  if (outcome_.has_value())
  {
    observation.outcome = outcome_->canonical();
    observation.outcome_success = outcome_success_.value_or(false);
  }
  if (last_field_interaction_.accepted)
    observation.interaction = "context:" + std::to_string(last_field_interaction_.context);
  if (field_runtime_ != nullptr)
  {
    field::FieldSnapshot snapshot;
    if (auto status = field_runtime_->capture_snapshot(snapshot); !status.is_ok())
      return status;
    observation.scene_key = snapshot.place.value();
    if (observation.scene_key.empty())
      observation.scene_key = "default";
    auto logical_position = [](std::int32_t x, std::int32_t y) -> presentation::LogicalPosition
    {
      constexpr std::int64_t kCellLogicalScale = 16;
      const std::int64_t scaled_x = static_cast<std::int64_t>(x) * kCellLogicalScale;
      const std::int64_t scaled_y = static_cast<std::int64_t>(y) * kCellLogicalScale;
      return presentation::LogicalPosition{static_cast<std::int32_t>(scaled_x), static_cast<std::int32_t>(scaled_y)};
    };
    presentation::PresentationEntityObservation leader;
    leader.id = "leader";
    leader.kind = "leader";
    leader.position = logical_position(snapshot.leader.x, snapshot.leader.y);
    leader.state = "facing=" + std::string(content::to_string(snapshot.leader.facing)) +
                   ";steps=" + std::to_string(snapshot.leader.steps);
    observation.entities.push_back(std::move(leader));
    for (const field::FieldActorSnapshot& actor : snapshot.actors)
    {
      presentation::PresentationEntityObservation entry;
      entry.id = actor.id.value();
      entry.kind = "actor";
      entry.position = logical_position(actor.x, actor.y);
      entry.state = "facing=" + std::string(content::to_string(actor.facing)) + ";steps=" + std::to_string(actor.steps);
      observation.entities.push_back(std::move(entry));
    }
    for (const field::FieldObjectSnapshot& object : snapshot.objects)
    {
      presentation::PresentationEntityObservation entry;
      entry.id = object.id.value();
      entry.kind = "object";
      entry.position = logical_position(object.x, object.y);
      entry.state = object.solid ? "solid" : "open";
      observation.entities.push_back(std::move(entry));
    }
    std::sort(observation.entities.begin(), observation.entities.end(),
              [](const presentation::PresentationEntityObservation& first,
                 const presentation::PresentationEntityObservation& second)
              { return std::tie(first.id, first.kind) < std::tie(second.id, second.kind); });
  }
  else
  {
    observation.scene_key = "default";
  }
  observation.signals = pending_presentation_signals_;
  std::string next_focus = presentation_focus_;
  for (const std::string& signal : observation.signals)
  {
    constexpr std::string_view kFocusPrefix = "focus.";
    if (signal.size() > kFocusPrefix.size() && signal.compare(0, kFocusPrefix.size(), kFocusPrefix) == 0)
      next_focus = signal.substr(kFocusPrefix.size());
  }
  observation.focused_element = next_focus;
  presentation::PresentationFrame frame;
  if (auto status = presentation_session_->evaluate(observation, simulation_.current_tick(), frame); !status.is_ok())
    return status;
  presentation_focus_ = std::move(next_focus);
  last_presentation_frame_ = std::move(frame);
  pending_presentation_signals_.clear();
  return core::Status::ok();
}

core::Status CampaignSession::presentation_emit_callback(void* context, std::string_view key)
{
  CampaignSession* session = static_cast<CampaignSession*>(context);
  if (session->presentation_session_ == nullptr)
    return refused("presentation.unavailable",
                   "Campaign '" + session->campaign_id_.canonical() + "' has no active presentation show");
  if (session->presentation_session_->retired())
    return refused("presentation.session_retired",
                   "Campaign '" + session->campaign_id_.canonical() + "' presentation session is retired");
  if (auto status = presentation::validate_capability_token(key); !status.is_ok())
    return status;
  if (session->pending_presentation_signals_.size() >= session->presentation_limits_.max_signals)
    return core::Status::error(core::ErrorCategory::resource_exhausted, "presentation.limit_exceeded",
                               "Presentation signal queue exceeds configured limit");
  session->pending_presentation_signals_.emplace_back(key);
  return core::Status::ok();
}

core::Status CampaignSession::write_script_flag(const content::ContentId& id, bool value)
{
  CampaignStateFlag* state = find_flag(flags_, id);
  if (state == nullptr)
    return invalid_campaign("campaign.unknown_flag",
                            "Campaign '" + campaign_id_.canonical() + "' has no flag '" + id.canonical() + "'");
  state->value = value;
  return core::Status::ok();
}

presentation::PresentationObservation map_battle_presentation_observation(const battle::BattleObservation& observation,
                                                                          std::uint64_t logical_tick,
                                                                          std::string scene_key)
{
  presentation::PresentationObservation mapped;
  mapped.logical_tick = logical_tick;
  mapped.scene_key = std::move(scene_key);
  if (mapped.scene_key.empty())
    mapped.scene_key = "battle";
  mapped.stage = mapped.scene_key;
  presentation::PresentationEntityObservation entity;
  entity.id = observation.subject.empty() ? observation.kind : observation.subject;
  entity.kind = "battle";
  entity.position = presentation::LogicalPosition{0, 0};
  entity.state = observation.kind + ":" + observation.key + "=" + std::to_string(observation.value);
  entity.visible = true;
  mapped.entities.push_back(std::move(entity));
  mapped.signals.push_back(observation.kind);
  return mapped;
}

} // namespace ct::campaign
