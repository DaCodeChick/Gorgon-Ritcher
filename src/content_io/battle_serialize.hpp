// Private canonical authored-content serialization helpers for battle profiles.
// Included inside the anonymous namespace of authored_content.cpp after presentation_serialize.hpp.

Core::Status EmitBattleProfilePayload(const CT::Content::BattleProfileDefinition& definition, std::string& out)
{
  out += "  label ";
  AppendQuoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += "  description ";
    AppendQuoted(out, definition.description);
    out.push_back('\n');
  }
  out += "  version " + std::to_string(definition.providerVersion) + "\n";
  out += "  script " + definition.script.target.Canonical() + "\n";
  out += "  provider " + definition.providerTag + "\n";
  out += "  player_team " + definition.playerTeam + "\n";
  out += "  scheduling " + std::string(CT::Content::ToString(definition.scheduling)) + "\n";
  out += "  ready_threshold " + std::to_string(definition.readyThreshold) + "\n";
  out += "  ready_reset " + std::to_string(definition.readyReset) + "\n";
  out += "  initial_readiness " + std::to_string(definition.initialReadiness) + "\n";
  out += "  party_max_active " + std::to_string(definition.partyMaxActive) + "\n";
  out += "  progression_xp_per_level " + std::to_string(definition.progressionXpPerLevel) + "\n";
  out += "  progression_attribute " + definition.progressionAttribute.Canonical() + "\n";
  std::vector<CT::Content::BattleHookBinding> hooks = definition.hooks;
  std::sort(hooks.begin(), hooks.end(), [](const auto& first, const auto& second) { return first.hook < second.hook; });
  for (const auto& hook : hooks)
    out += "  hook " + hook.hook + " " + hook.function + "\n";
  std::vector<CT::Content::BattleOutcomeDefinition> outcomes = definition.outcomes;
  std::sort(outcomes.begin(), outcomes.end(),
            [](const auto& first, const auto& second) { return first.token < second.token; });
  for (const auto& outcome : outcomes)
    out += "  outcome " + outcome.token + (outcome.success ? " true\n" : " false\n");
  for (const auto& attribute : definition.attributes)
  {
    out += "  attribute " + attribute.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, attribute.label);
    out.push_back('\n');
    out += "    range " + std::to_string(attribute.minimum) + " " + std::to_string(attribute.maximum) + "\n";
    out += "    initial " + std::to_string(attribute.initial) + "\n";
    if (attribute.defeatAtMinimum)
      out += "    defeat true\n";
    out += "  end\n";
  }
  for (const auto& status : definition.statuses)
  {
    out += "  status " + status.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, status.label);
    out.push_back('\n');
    out += "    duration " + std::to_string(status.duration) + "\n";
    out += "    stacking " + std::string(CT::Content::ToString(status.stacking)) + "\n";
    out += status.preventsAction ? "    prevents true\n" : "    prevents false\n";
    for (const auto& delta : status.modifiers)
      out += "    modifier " + delta.attribute.Canonical() + " " + std::to_string(delta.amount) + "\n";
    for (const auto& delta : status.periodic)
      out += "    periodic " + delta.attribute.Canonical() + " " + std::to_string(delta.amount) + "\n";
    out += "  end\n";
  }
  for (const auto& action : definition.actions)
  {
    out += "  action " + action.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, action.label);
    out.push_back('\n');
    out += "    target " + std::string(CT::Content::ToString(action.targetMode)) + "\n";
    for (const auto& cost : action.costs)
      out += "    cost " + cost.attribute.Canonical() + " " + std::to_string(cost.amount) + "\n";
    for (const auto& delta : action.baseDeltas)
      out += "    delta " + delta.attribute.Canonical() + " " + std::to_string(delta.amount) + "\n";
    if (action.appliesStatus.has_value())
      out += "    status " + action.appliesStatus->Canonical() + " " + std::to_string(action.statusTurns) + "\n";
    out += "    move " + std::to_string(action.moveDx) + " " + std::to_string(action.moveDy) + "\n";
    out += "    roll " + std::to_string(action.rollBound) + "\n";
    out += "  end\n";
  }
  for (const auto& equipment : definition.equipment)
  {
    out += "  equipment " + equipment.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, equipment.label);
    out.push_back('\n');
    out += "    slot " + equipment.slot + "\n";
    for (const auto& delta : equipment.bonuses)
      out += "    bonus " + delta.attribute.Canonical() + " " + std::to_string(delta.amount) + "\n";
    out += "  end\n";
  }
  for (const auto& character : definition.characters)
  {
    out += "  character " + character.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, character.label);
    out.push_back('\n');
    for (const auto& delta : character.attributes)
      out += "    attribute " + delta.attribute.Canonical() + " " + std::to_string(delta.amount) + "\n";
    for (const auto& action : character.actions)
      out += "    action " + action.Canonical() + "\n";
    for (const auto& equipment : character.equipment)
      out += "    equipment " + equipment.Canonical() + "\n";
    for (const auto& slot : character.equipmentSlots)
      out += "    slot " + slot + "\n";
    for (const auto& tag : character.tags)
      out += "    tag " + tag + "\n";
    out += "  end\n";
  }
  for (const auto& encounter : definition.encounters)
  {
    out += "  encounter " + encounter.id.Canonical() + "\n";
    out += "    label ";
    AppendQuoted(out, encounter.label);
    out.push_back('\n');
    for (const auto& participant : encounter.participants)
    {
      out += "    participant " + participant.slot + " " + participant.character.Canonical() + " " + participant.team +
             " " + CT::Content::ToString(participant.controller) + " " + std::to_string(participant.x) + " " +
             std::to_string(participant.y) + "\n";
      for (const auto& equipment : participant.equipment)
        out += "    equip " + equipment.Canonical() + "\n";
    }
    for (const auto& reward : encounter.rewards)
      out += "    reward " + reward.token + " " + reward.counter.target.Canonical() + " " +
             std::to_string(reward.base) + (reward.progression ? " progress\n" : "\n");
    for (const auto& consequence : encounter.consequences)
      out += "    consequence " + consequence.token + " " + consequence.flag.target.Canonical() + " " +
             (consequence.value ? "true\n" : "false\n");
    out += "  end\n";
  }
  return Core::Status::Ok();
}
