#include <ct/content/definition.hpp>

#include <algorithm>
#include <array>
#include <set>
#include <string_view>

namespace ct::content
{
namespace
{
bool lower_token(std::string_view value) noexcept
{
  if (value.empty())
    return false;
  for (std::size_t index = 0; index < value.size(); ++index)
  {
    const char character = value[index];
    if (index == 0)
    {
      if (character < 'a' || character > 'z')
        return false;
    }
    else if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_'))
      return false;
  }
  return true;
}

core::Status invalid(std::string message)
{
  return core::Status::error(core::ErrorCategory::validation, "content.invalid_battle_profile", std::move(message));
}

bool same_family(const ContentId& id, std::string_view family) noexcept
{
  return id.family().value() == family;
}

core::Status validate_deltas(const std::vector<BattleDelta>& deltas, const std::set<std::string>& attributes,
                             bool require_nonzero, bool require_positive, const char* what)
{
  std::set<std::string> seen;
  for (const BattleDelta& delta : deltas)
  {
    if (!same_family(delta.attribute, kBattleAttributeFamily) || attributes.count(delta.attribute.canonical()) == 0)
      return invalid(std::string(what) + " references unknown attribute '" + delta.attribute.canonical() + "'");
    if (require_nonzero && delta.amount == 0)
      return invalid(std::string(what) + " delta must be nonzero");
    if (require_positive && delta.amount <= 0)
      return invalid(std::string(what) + " amount must be positive");
    if (!seen.insert(delta.attribute.canonical()).second)
      return invalid(std::string(what) + " contains duplicate attribute '" + delta.attribute.canonical() + "'");
  }
  return core::Status::ok();
}

} // namespace

const char* to_string(BattleScheduling value) noexcept
{
  switch (value)
  {
    case BattleScheduling::atb:
      return "atb";
    case BattleScheduling::round:
      return "round";
  }
  return "atb";
}

const char* to_string(BattleTargetMode value) noexcept
{
  switch (value)
  {
    case BattleTargetMode::enemy:
      return "enemy";
    case BattleTargetMode::ally:
      return "ally";
    case BattleTargetMode::self:
      return "self";
    case BattleTargetMode::all_enemies:
      return "all_enemies";
  }
  return "enemy";
}

const char* to_string(BattleController value) noexcept
{
  switch (value)
  {
    case BattleController::manual:
      return "manual";
    case BattleController::enemy:
      return "enemy";
  }
  return "manual";
}

const char* to_string(BattleStacking value) noexcept
{
  switch (value)
  {
    case BattleStacking::refresh:
      return "refresh";
    case BattleStacking::stack:
      return "stack";
    case BattleStacking::replace:
      return "replace";
  }
  return "refresh";
}

const std::vector<std::string_view>& battle_hook_catalog() noexcept
{
  static const std::vector<std::string_view> hooks = {"attribute_final",  "action_eligible",      "select_targets",
                                                      "schedule_gain",    "resolve_action",       "status_process",
                                                      "movement_policy",  "enemy_decision",       "victory_evaluate",
                                                      "reward_calculate", "campaign_consequence", "initialize"};
  return hooks;
}

/// @brief Validates structural shape and local references of a battle profile definition.
/// @param definition Profile to validate.
/// @param limits Content length limits.
/// @return Status::ok() or a structured validation status.
core::Status validate_battle_profile(const BattleProfileDefinition& definition, const ContentLimits& limits)
{
  if (!same_family(definition.id, kBattleProfileFamily))
    return invalid("battle profile identity must use family '" + std::string(kBattleProfileFamily) + "'");
  if (core::Status status = validate_content_label(definition.label, limits); !status)
    return status;
  if (!definition.description.empty() && definition.description.size() > limits.max_description_length)
    return invalid("battle profile description exceeds limit");
  if (definition.provider_version == 0)
    return invalid("battle provider version must be positive");
  if (!lower_token(definition.provider_tag))
    return invalid("battle provider tag must be a lowercase identifier");
  if (!lower_token(definition.player_team))
    return invalid("battle player team token must be a lowercase identifier");
  if (definition.script.expected_family.value() != kScriptDefinitionFamily)
    return invalid("battle profile script reference must expected family script.luau");
  if (!(definition.scheduling == BattleScheduling::atb || definition.scheduling == BattleScheduling::round))
    return invalid("invalid battle scheduling policy");
  if (definition.ready_threshold <= 0 || definition.ready_reset < 0 || definition.initial_readiness < 0)
    return invalid("battle scheduling thresholds must be bounded nonnegative values with a positive threshold");
  if (definition.party_max_active == 0)
    return invalid("battle party active limit must be positive");
  if (definition.progression_xp_per_level <= 0)
    return invalid("battle progression interval must be positive");

  std::set<std::string> attribute_ids;
  for (const BattleAttributeDefinition& attribute : definition.attributes)
  {
    if (!same_family(attribute.id, kBattleAttributeFamily))
      return invalid("attribute declares an unexpected identity family");
    if (!attribute_ids.insert(attribute.id.canonical()).second)
      return invalid("duplicate battle attribute '" + attribute.id.canonical() + "'");
    if (core::Status status = validate_content_label(attribute.label, limits); !status)
      return status;
    if (attribute.minimum > attribute.maximum || attribute.initial < attribute.minimum ||
        attribute.initial > attribute.maximum)
      return invalid("attribute '" + attribute.id.canonical() + "' has inconsistent bounds");
  }
  if (attribute_ids.count(definition.progression_attribute.canonical()) == 0)
    return invalid("progression attribute references an unknown battle attribute");

  std::set<std::string> status_ids;
  for (const BattleStatusDefinition& status_def : definition.statuses)
  {
    if (!same_family(status_def.id, kBattleStatusFamily) || !status_ids.insert(status_def.id.canonical()).second)
      return invalid("duplicate or misfamily battle status '" + status_def.id.canonical() + "'");
    if (core::Status status = validate_content_label(status_def.label, limits); !status)
      return status;
    if (status_def.duration <= 0)
      return invalid("status duration must be positive");
    if (core::Status status = validate_deltas(status_def.modifiers, attribute_ids, true, false, "status modifier");
        !status)
      return status;
    if (core::Status status = validate_deltas(status_def.periodic, attribute_ids, true, false, "status periodic");
        !status)
      return status;
  }

  std::set<std::string> action_ids;
  for (const BattleActionDefinition& action : definition.actions)
  {
    if (!same_family(action.id, kBattleActionFamily) || !action_ids.insert(action.id.canonical()).second)
      return invalid("duplicate or misfamily battle action '" + action.id.canonical() + "'");
    if (core::Status status = validate_content_label(action.label, limits); !status)
      return status;
    if (action.costs.empty())
      return invalid("action '" + action.id.canonical() + "' requires at least one declared cost");
    if (core::Status status = validate_deltas(action.costs, attribute_ids, true, true, "action cost"); !status)
      return status;
    if (core::Status status = validate_deltas(action.base_deltas, attribute_ids, true, false, "action delta"); !status)
      return status;
    if (action.applies_status.has_value())
    {
      if (!same_family(*action.applies_status, kBattleStatusFamily) ||
          status_ids.count(action.applies_status->canonical()) == 0)
        return invalid("action status reference is unknown");
      if (action.status_turns <= 0)
        return invalid("action status duration must be positive");
    }
    else if (action.status_turns != 0)
      return invalid("action status turns require a status reference");
    if (action.roll_bound < 0)
      return invalid("action roll bound must be nonnegative");
    if (action.move_dx == 0 && action.move_dy == 0 && (action.base_deltas.empty() || action.applies_status.has_value()))
    {
      // Movement-only or status-only actions are allowed; this branch documents no restriction.
    }
  }

  std::set<std::string> equipment_ids;
  for (const BattleEquipmentDefinition& equipment : definition.equipment)
  {
    if (!same_family(equipment.id, kBattleEquipmentFamily) || !equipment_ids.insert(equipment.id.canonical()).second)
      return invalid("duplicate or misfamily battle equipment '" + equipment.id.canonical() + "'");
    if (core::Status status = validate_content_label(equipment.label, limits); !status)
      return status;
    if (!lower_token(equipment.slot))
      return invalid("equipment slot must be a lowercase identifier");
    if (core::Status status = validate_deltas(equipment.bonuses, attribute_ids, true, false, "equipment bonus");
        !status)
      return status;
  }

  std::set<std::string> character_ids;
  for (const BattleCharacterDefinition& character : definition.characters)
  {
    if (!same_family(character.id, kBattleCharacterFamily) || !character_ids.insert(character.id.canonical()).second)
      return invalid("duplicate or misfamily battle character '" + character.id.canonical() + "'");
    if (core::Status status = validate_content_label(character.label, limits); !status)
      return status;
    if (core::Status status = validate_deltas(character.attributes, attribute_ids, true, false, "character attribute");
        !status)
      return status;
    if (character.actions.empty())
      return invalid("character requires at least one action");
    std::set<std::string> seen_actions;
    for (const ContentId& action : character.actions)
      if (!action_ids.count(action.canonical()) || !seen_actions.insert(action.canonical()).second)
        return invalid("character references an unknown or duplicate action");
    std::set<std::string> slots;
    for (const std::string& slot : character.equipment_slots)
      if (!lower_token(slot) || !slots.insert(slot).second)
        return invalid("character equipment slots must be unique lowercase identifiers");
    std::set<std::string> seen_equipment;
    for (const ContentId& equipment_id : character.equipment)
    {
      if (!equipment_ids.count(equipment_id.canonical()) || !seen_equipment.insert(equipment_id.canonical()).second)
        return invalid("character references unknown or duplicate equipment");
      for (const BattleEquipmentDefinition& equipment : definition.equipment)
        if (equipment.id == equipment_id && slots.count(equipment.slot) == 0)
          return invalid("character default equipment slot is not accepted by the character");
    }
    std::set<std::string> tags;
    for (const std::string& tag : character.tags)
      if (!lower_token(tag) || !tags.insert(tag).second)
        return invalid("character tags must be unique lowercase identifiers");
  }

  std::set<std::string> hook_names;
  for (std::string_view hook : battle_hook_catalog())
    hook_names.insert(std::string(hook));
  std::set<std::string> bound_hooks;
  for (const BattleHookBinding& binding : definition.hooks)
  {
    if (hook_names.count(binding.hook) == 0 || !bound_hooks.insert(binding.hook).second)
      return invalid("unknown or duplicate rule hook binding '" + binding.hook + "'");
    if (!lower_token(binding.function))
      return invalid("rule hook function must be a lowercase identifier");
  }
  for (std::string_view hook : battle_hook_catalog())
    if (bound_hooks.count(std::string(hook)) == 0)
      return invalid("battle provider is missing required rule hook binding '" + std::string(hook) + "'");

  std::set<std::string> outcomes;
  for (const BattleOutcomeDefinition& outcome : definition.outcomes)
    if (!lower_token(outcome.token) || outcome.token == "continue" || !outcomes.insert(outcome.token).second)
      return invalid("outcome tokens must be unique lowercase identifiers and must not be 'continue'");

  std::set<std::string> encounter_ids;
  for (const BattleEncounterDefinition& encounter : definition.encounters)
  {
    if (!same_family(encounter.id, kBattleEncounterFamily) || !encounter_ids.insert(encounter.id.canonical()).second)
      return invalid("duplicate or misfamily battle encounter '" + encounter.id.canonical() + "'");
    if (core::Status status = validate_content_label(encounter.label, limits); !status)
      return status;
    if (encounter.participants.empty())
      return invalid("encounter requires at least one participant");
    std::set<std::string> slots;
    for (const BattleEncounterParticipant& participant : encounter.participants)
    {
      if (!lower_token(participant.slot) || !slots.insert(participant.slot).second)
        return invalid("encounter participant slots must be unique lowercase identifiers");
      if (character_ids.count(participant.character.canonical()) == 0)
        return invalid("encounter participant references an unknown character");
      if (!lower_token(participant.team))
        return invalid("encounter participant team must be a lowercase identifier");
      if (participant.x < -1024 || participant.x > 1024 || participant.y < -1024 || participant.y > 1024)
        return invalid("encounter participant position must be within the bounded logical plane");
      const BattleCharacterDefinition* character = nullptr;
      for (const BattleCharacterDefinition& candidate : definition.characters)
        if (candidate.id == participant.character)
          character = &candidate;
      if (character == nullptr)
        return invalid("encounter participant character was not found");
      for (const ContentId& equipment_id : participant.equipment)
      {
        const BattleEquipmentDefinition* equipment = nullptr;
        for (const BattleEquipmentDefinition& candidate : definition.equipment)
          if (candidate.id == equipment_id)
            equipment = &candidate;
        if (equipment == nullptr)
          return invalid("encounter participant equipment is unknown");
        if (std::find(character->equipment_slots.begin(), character->equipment_slots.end(), equipment->slot) ==
            character->equipment_slots.end())
          return invalid("encounter participant equipment slot is not accepted by the character");
      }
    }
    std::set<std::string> reward_tokens;
    for (const BattleRewardDefinition& reward : encounter.rewards)
    {
      if (!lower_token(reward.token) || !reward_tokens.insert(reward.token).second)
        return invalid("encounter reward tokens must be unique lowercase identifiers");
      if (reward.counter.expected_family.value() != kCampaignCounterFamily)
        return invalid("encounter reward must reference a campaign counter");
      if (reward.base < 0)
        return invalid("encounter reward base must be nonnegative");
    }
    std::set<std::string> consequence_tokens;
    for (const BattleConsequenceDefinition& consequence : encounter.consequences)
    {
      if (!lower_token(consequence.token) || !consequence_tokens.insert(consequence.token).second)
        return invalid("encounter consequence tokens must be unique lowercase identifiers");
      if (consequence.flag.expected_family.value() != kCampaignFlagFamily)
        return invalid("encounter consequence must reference a campaign flag");
    }
  }
  return core::Status::ok();
}

void normalize_battle_profile(BattleProfileDefinition& definition)
{
  auto by_id = [](const auto& first, const auto& second) { return first.id.canonical() < second.id.canonical(); };
  std::sort(definition.attributes.begin(), definition.attributes.end(), by_id);
  std::sort(definition.statuses.begin(), definition.statuses.end(), by_id);
  std::sort(definition.actions.begin(), definition.actions.end(), by_id);
  std::sort(definition.equipment.begin(), definition.equipment.end(), by_id);
  std::sort(definition.characters.begin(), definition.characters.end(), by_id);
  std::sort(definition.encounters.begin(), definition.encounters.end(), by_id);
  std::sort(definition.hooks.begin(), definition.hooks.end(),
            [](const BattleHookBinding& first, const BattleHookBinding& second) { return first.hook < second.hook; });
  std::sort(definition.outcomes.begin(), definition.outcomes.end(),
            [](const BattleOutcomeDefinition& first, const BattleOutcomeDefinition& second)
            { return first.token < second.token; });
}

} // namespace ct::content
