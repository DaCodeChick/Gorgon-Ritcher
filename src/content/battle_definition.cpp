#include <ct/content/definition.hpp>

#include <algorithm>
#include <array>
#include <set>
#include <string_view>

namespace CT::Content
{
namespace
{
bool LowerToken(std::string_view value) noexcept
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

Core::Status Invalid(std::string message)
{
  return Core::Status::Error(Core::ErrorCategory::Validation, "content.invalid_battle_profile", std::move(message));
}

bool SameFamily(const ContentID& id, std::string_view family) noexcept
{
  return id.Family().Value() == family;
}

Core::Status ValidateDeltas(const std::vector<BattleDelta>& deltas, const std::set<std::string>& attributes,
                            bool requireNonzero, bool requirePositive, const char* what)
{
  std::set<std::string> seen;
  for (const BattleDelta& delta : deltas)
  {
    if (!SameFamily(delta.attribute, BattleAttributeFamily) || attributes.count(delta.attribute.Canonical()) == 0)
      return Invalid(std::string(what) + " references unknown attribute '" + delta.attribute.Canonical() + "'");
    if (requireNonzero && delta.amount == 0)
      return Invalid(std::string(what) + " delta must be nonzero");
    if (requirePositive && delta.amount <= 0)
      return Invalid(std::string(what) + " amount must be positive");
    if (!seen.insert(delta.attribute.Canonical()).second)
      return Invalid(std::string(what) + " contains duplicate attribute '" + delta.attribute.Canonical() + "'");
  }
  return Core::Status::Ok();
}

} // namespace

const char* ToString(BattleScheduling value) noexcept
{
  switch (value)
  {
    case BattleScheduling::ATB:
      return "atb";
    case BattleScheduling::Round:
      return "round";
  }
  return "atb";
}

const char* ToString(BattleTargetMode value) noexcept
{
  switch (value)
  {
    case BattleTargetMode::Enemy:
      return "enemy";
    case BattleTargetMode::Ally:
      return "ally";
    case BattleTargetMode::Self:
      return "self";
    case BattleTargetMode::AllEnemies:
      return "all_enemies";
  }
  return "enemy";
}

const char* ToString(BattleController value) noexcept
{
  switch (value)
  {
    case BattleController::Manual:
      return "manual";
    case BattleController::Enemy:
      return "enemy";
  }
  return "manual";
}

const char* ToString(BattleStacking value) noexcept
{
  switch (value)
  {
    case BattleStacking::Refresh:
      return "refresh";
    case BattleStacking::Stack:
      return "stack";
    case BattleStacking::Replace:
      return "replace";
  }
  return "refresh";
}

const std::vector<std::string_view>& BattleHookCatalog() noexcept
{
  static const std::vector<std::string_view> Hooks = {"attribute_final",  "action_eligible",      "select_targets",
                                                      "schedule_gain",    "resolve_action",       "status_process",
                                                      "movement_policy",  "enemy_decision",       "victory_evaluate",
                                                      "reward_calculate", "campaign_consequence", "initialize"};
  return Hooks;
}

/// @brief Validates structural shape and local references of a battle profile definition.
/// @param definition Profile to validate.
/// @param limits Content length limits.
/// @return Status::Ok() or a structured validation status.
Core::Status ValidateBattleProfile(const BattleProfileDefinition& definition, const ContentLimits& limits)
{
  if (!SameFamily(definition.id, BattleProfileFamily))
    return Invalid("battle profile identity must use family '" + std::string(BattleProfileFamily) + "'");
  if (Core::Status status = ValidateContentLabel(definition.label, limits); !status)
    return status;
  if (!definition.description.empty() && definition.description.size() > limits.maxDescriptionLength)
    return Invalid("battle profile description exceeds limit");
  if (definition.providerVersion == 0)
    return Invalid("battle provider version must be positive");
  if (!LowerToken(definition.providerTag))
    return Invalid("battle provider tag must be a lowercase identifier");
  if (!LowerToken(definition.playerTeam))
    return Invalid("battle player team token must be a lowercase identifier");
  if (definition.script.expectedFamily.Value() != ScriptDefinitionFamily)
    return Invalid("battle profile script reference must expected family script.luau");
  if (!(definition.scheduling == BattleScheduling::ATB || definition.scheduling == BattleScheduling::Round))
    return Invalid("invalid battle scheduling policy");
  if (definition.readyThreshold <= 0 || definition.readyReset < 0 || definition.initialReadiness < 0)
    return Invalid("battle scheduling thresholds must be bounded nonnegative values with a positive threshold");
  if (definition.partyMaxActive == 0)
    return Invalid("battle party active limit must be positive");
  if (definition.progressionXpPerLevel <= 0)
    return Invalid("battle progression interval must be positive");

  std::set<std::string> attributeIds;
  for (const BattleAttributeDefinition& attribute : definition.attributes)
  {
    if (!SameFamily(attribute.id, BattleAttributeFamily))
      return Invalid("attribute declares an unexpected identity family");
    if (!attributeIds.insert(attribute.id.Canonical()).second)
      return Invalid("duplicate battle attribute '" + attribute.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(attribute.label, limits); !status)
      return status;
    if (attribute.minimum > attribute.maximum || attribute.initial < attribute.minimum ||
        attribute.initial > attribute.maximum)
      return Invalid("attribute '" + attribute.id.Canonical() + "' has inconsistent bounds");
  }
  if (attributeIds.count(definition.progressionAttribute.Canonical()) == 0)
    return Invalid("progression attribute references an unknown battle attribute");

  std::set<std::string> statusIds;
  for (const BattleStatusDefinition& statusDef : definition.statuses)
  {
    if (!SameFamily(statusDef.id, BattleStatusFamily) || !statusIds.insert(statusDef.id.Canonical()).second)
      return Invalid("duplicate or misfamily battle status '" + statusDef.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(statusDef.label, limits); !status)
      return status;
    if (statusDef.duration <= 0)
      return Invalid("status duration must be positive");
    if (Core::Status status = ValidateDeltas(statusDef.modifiers, attributeIds, true, false, "status modifier");
        !status)
      return status;
    if (Core::Status status = ValidateDeltas(statusDef.periodic, attributeIds, true, false, "status periodic"); !status)
      return status;
  }

  std::set<std::string> actionIds;
  for (const BattleActionDefinition& action : definition.actions)
  {
    if (!SameFamily(action.id, BattleActionFamily) || !actionIds.insert(action.id.Canonical()).second)
      return Invalid("duplicate or misfamily battle action '" + action.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(action.label, limits); !status)
      return status;
    if (action.costs.empty())
      return Invalid("action '" + action.id.Canonical() + "' requires at least one declared cost");
    if (Core::Status status = ValidateDeltas(action.costs, attributeIds, true, true, "action cost"); !status)
      return status;
    if (Core::Status status = ValidateDeltas(action.baseDeltas, attributeIds, true, false, "action delta"); !status)
      return status;
    if (action.appliesStatus.has_value())
    {
      if (!SameFamily(*action.appliesStatus, BattleStatusFamily) ||
          statusIds.count(action.appliesStatus->Canonical()) == 0)
        return Invalid("action status reference is unknown");
      if (action.statusTurns <= 0)
        return Invalid("action status duration must be positive");
    }
    else if (action.statusTurns != 0)
      return Invalid("action status turns require a status reference");
    if (action.rollBound < 0)
      return Invalid("action roll bound must be nonnegative");
    if (action.moveDx == 0 && action.moveDy == 0 && (action.baseDeltas.empty() || action.appliesStatus.has_value()))
    {
      // Movement-only or status-only actions are allowed; this branch documents no restriction.
    }
  }

  std::set<std::string> equipmentIds;
  for (const BattleEquipmentDefinition& equipment : definition.equipment)
  {
    if (!SameFamily(equipment.id, BattleEquipmentFamily) || !equipmentIds.insert(equipment.id.Canonical()).second)
      return Invalid("duplicate or misfamily battle equipment '" + equipment.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(equipment.label, limits); !status)
      return status;
    if (!LowerToken(equipment.slot))
      return Invalid("equipment slot must be a lowercase identifier");
    if (Core::Status status = ValidateDeltas(equipment.bonuses, attributeIds, true, false, "equipment bonus"); !status)
      return status;
  }

  std::set<std::string> characterIds;
  for (const BattleCharacterDefinition& character : definition.characters)
  {
    if (!SameFamily(character.id, BattleCharacterFamily) || !characterIds.insert(character.id.Canonical()).second)
      return Invalid("duplicate or misfamily battle character '" + character.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(character.label, limits); !status)
      return status;
    if (Core::Status status = ValidateDeltas(character.attributes, attributeIds, true, false, "character attribute");
        !status)
      return status;
    if (character.actions.empty())
      return Invalid("character requires at least one action");
    std::set<std::string> seenActions;
    for (const ContentID& action : character.actions)
      if (!actionIds.count(action.Canonical()) || !seenActions.insert(action.Canonical()).second)
        return Invalid("character references an unknown or duplicate action");
    std::set<std::string> slots;
    for (const std::string& slot : character.equipmentSlots)
      if (!LowerToken(slot) || !slots.insert(slot).second)
        return Invalid("character equipment slots must be unique lowercase identifiers");
    std::set<std::string> seenEquipment;
    for (const ContentID& equipmentID : character.equipment)
    {
      if (!equipmentIds.count(equipmentID.Canonical()) || !seenEquipment.insert(equipmentID.Canonical()).second)
        return Invalid("character references unknown or duplicate equipment");
      for (const BattleEquipmentDefinition& equipment : definition.equipment)
        if (equipment.id == equipmentID && slots.count(equipment.slot) == 0)
          return Invalid("character default equipment slot is not accepted by the character");
    }
    std::set<std::string> tags;
    for (const std::string& tag : character.tags)
      if (!LowerToken(tag) || !tags.insert(tag).second)
        return Invalid("character tags must be unique lowercase identifiers");
  }

  std::set<std::string> hookNames;
  for (std::string_view hook : BattleHookCatalog())
    hookNames.insert(std::string(hook));
  std::set<std::string> boundHooks;
  for (const BattleHookBinding& binding : definition.hooks)
  {
    if (hookNames.count(binding.hook) == 0 || !boundHooks.insert(binding.hook).second)
      return Invalid("unknown or duplicate rule hook binding '" + binding.hook + "'");
    if (!LowerToken(binding.function))
      return Invalid("rule hook function must be a lowercase identifier");
  }
  for (std::string_view hook : BattleHookCatalog())
    if (boundHooks.count(std::string(hook)) == 0)
      return Invalid("battle provider is missing required rule hook binding '" + std::string(hook) + "'");

  std::set<std::string> outcomes;
  for (const BattleOutcomeDefinition& outcome : definition.outcomes)
    if (!LowerToken(outcome.token) || outcome.token == "continue" || !outcomes.insert(outcome.token).second)
      return Invalid("outcome tokens must be unique lowercase identifiers and must not be 'continue'");

  std::set<std::string> encounterIds;
  for (const BattleEncounterDefinition& encounter : definition.encounters)
  {
    if (!SameFamily(encounter.id, BattleEncounterFamily) || !encounterIds.insert(encounter.id.Canonical()).second)
      return Invalid("duplicate or misfamily battle encounter '" + encounter.id.Canonical() + "'");
    if (Core::Status status = ValidateContentLabel(encounter.label, limits); !status)
      return status;
    if (encounter.participants.empty())
      return Invalid("encounter requires at least one participant");
    std::set<std::string> slots;
    for (const BattleEncounterParticipant& participant : encounter.participants)
    {
      if (!LowerToken(participant.slot) || !slots.insert(participant.slot).second)
        return Invalid("encounter participant slots must be unique lowercase identifiers");
      if (characterIds.count(participant.character.Canonical()) == 0)
        return Invalid("encounter participant references an unknown character");
      if (!LowerToken(participant.team))
        return Invalid("encounter participant team must be a lowercase identifier");
      if (participant.x < -1024 || participant.x > 1024 || participant.y < -1024 || participant.y > 1024)
        return Invalid("encounter participant position must be within the bounded logical plane");
      const BattleCharacterDefinition* character = nullptr;
      for (const BattleCharacterDefinition& candidate : definition.characters)
        if (candidate.id == participant.character)
          character = &candidate;
      if (character == nullptr)
        return Invalid("encounter participant character was not found");
      for (const ContentID& equipmentID : participant.equipment)
      {
        const BattleEquipmentDefinition* equipment = nullptr;
        for (const BattleEquipmentDefinition& candidate : definition.equipment)
          if (candidate.id == equipmentID)
            equipment = &candidate;
        if (equipment == nullptr)
          return Invalid("encounter participant equipment is unknown");
        if (std::find(character->equipmentSlots.begin(), character->equipmentSlots.end(), equipment->slot) ==
            character->equipmentSlots.end())
          return Invalid("encounter participant equipment slot is not accepted by the character");
      }
    }
    std::set<std::string> rewardTokens;
    for (const BattleRewardDefinition& reward : encounter.rewards)
    {
      if (!LowerToken(reward.token) || !rewardTokens.insert(reward.token).second)
        return Invalid("encounter reward tokens must be unique lowercase identifiers");
      if (reward.counter.expectedFamily.Value() != CampaignCounterFamily)
        return Invalid("encounter reward must reference a campaign counter");
      if (reward.base < 0)
        return Invalid("encounter reward base must be nonnegative");
    }
    std::set<std::string> consequenceTokens;
    for (const BattleConsequenceDefinition& consequence : encounter.consequences)
    {
      if (!LowerToken(consequence.token) || !consequenceTokens.insert(consequence.token).second)
        return Invalid("encounter consequence tokens must be unique lowercase identifiers");
      if (consequence.flag.expectedFamily.Value() != CampaignFlagFamily)
        return Invalid("encounter consequence must reference a campaign flag");
    }
  }
  return Core::Status::Ok();
}

void NormalizeBattleProfile(BattleProfileDefinition& definition)
{
  auto byID = [](const auto& first, const auto& second) { return first.id.Canonical() < second.id.Canonical(); };
  std::sort(definition.attributes.begin(), definition.attributes.end(), byID);
  std::sort(definition.statuses.begin(), definition.statuses.end(), byID);
  std::sort(definition.actions.begin(), definition.actions.end(), byID);
  std::sort(definition.equipment.begin(), definition.equipment.end(), byID);
  std::sort(definition.characters.begin(), definition.characters.end(), byID);
  std::sort(definition.encounters.begin(), definition.encounters.end(), byID);
  std::sort(definition.hooks.begin(), definition.hooks.end(),
            [](const BattleHookBinding& first, const BattleHookBinding& second) { return first.hook < second.hook; });
  std::sort(definition.outcomes.begin(), definition.outcomes.end(),
            [](const BattleOutcomeDefinition& first, const BattleOutcomeDefinition& second)
            { return first.token < second.token; });
}

} // namespace CT::Content
