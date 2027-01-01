// Private canonical authored-content serialization helpers for battle profiles.
// Included inside the anonymous namespace of authored_content.cpp after presentation_serialize.hpp.

core::Status emit_battle_profile_payload(const ct::content::BattleProfileDefinition& definition, std::string& out)
{
  out += "  label ";
  append_quoted(out, definition.label);
  out.push_back('\n');
  if (!definition.description.empty())
  {
    out += "  description ";
    append_quoted(out, definition.description);
    out.push_back('\n');
  }
  out += "  version " + std::to_string(definition.provider_version) + "\n";
  out += "  script " + definition.script.target.canonical() + "\n";
  out += "  provider " + definition.provider_tag + "\n";
  out += "  player_team " + definition.player_team + "\n";
  out += "  scheduling " + std::string(ct::content::to_string(definition.scheduling)) + "\n";
  out += "  ready_threshold " + std::to_string(definition.ready_threshold) + "\n";
  out += "  ready_reset " + std::to_string(definition.ready_reset) + "\n";
  out += "  initial_readiness " + std::to_string(definition.initial_readiness) + "\n";
  out += "  party_max_active " + std::to_string(definition.party_max_active) + "\n";
  out += "  progression_xp_per_level " + std::to_string(definition.progression_xp_per_level) + "\n";
  out += "  progression_attribute " + definition.progression_attribute.canonical() + "\n";
  std::vector<ct::content::BattleHookBinding> hooks = definition.hooks;
  std::sort(hooks.begin(), hooks.end(), [](const auto& first, const auto& second) { return first.hook < second.hook; });
  for (const auto& hook : hooks)
    out += "  hook " + hook.hook + " " + hook.function + "\n";
  std::vector<ct::content::BattleOutcomeDefinition> outcomes = definition.outcomes;
  std::sort(outcomes.begin(), outcomes.end(),
            [](const auto& first, const auto& second) { return first.token < second.token; });
  for (const auto& outcome : outcomes)
    out += "  outcome " + outcome.token + (outcome.success ? " true\n" : " false\n");
  for (const auto& attribute : definition.attributes)
  {
    out += "  attribute " + attribute.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, attribute.label);
    out.push_back('\n');
    out += "    range " + std::to_string(attribute.minimum) + " " + std::to_string(attribute.maximum) + "\n";
    out += "    initial " + std::to_string(attribute.initial) + "\n";
    if (attribute.defeat_at_minimum)
      out += "    defeat true\n";
    out += "  end\n";
  }
  for (const auto& status : definition.statuses)
  {
    out += "  status " + status.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, status.label);
    out.push_back('\n');
    out += "    duration " + std::to_string(status.duration) + "\n";
    out += "    stacking " + std::string(ct::content::to_string(status.stacking)) + "\n";
    out += status.prevents_action ? "    prevents true\n" : "    prevents false\n";
    for (const auto& delta : status.modifiers)
      out += "    modifier " + delta.attribute.canonical() + " " + std::to_string(delta.amount) + "\n";
    for (const auto& delta : status.periodic)
      out += "    periodic " + delta.attribute.canonical() + " " + std::to_string(delta.amount) + "\n";
    out += "  end\n";
  }
  for (const auto& action : definition.actions)
  {
    out += "  action " + action.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, action.label);
    out.push_back('\n');
    out += "    target " + std::string(ct::content::to_string(action.target_mode)) + "\n";
    for (const auto& cost : action.costs)
      out += "    cost " + cost.attribute.canonical() + " " + std::to_string(cost.amount) + "\n";
    for (const auto& delta : action.base_deltas)
      out += "    delta " + delta.attribute.canonical() + " " + std::to_string(delta.amount) + "\n";
    if (action.applies_status.has_value())
      out += "    status " + action.applies_status->canonical() + " " + std::to_string(action.status_turns) + "\n";
    out += "    move " + std::to_string(action.move_dx) + " " + std::to_string(action.move_dy) + "\n";
    out += "    roll " + std::to_string(action.roll_bound) + "\n";
    out += "  end\n";
  }
  for (const auto& equipment : definition.equipment)
  {
    out += "  equipment " + equipment.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, equipment.label);
    out.push_back('\n');
    out += "    slot " + equipment.slot + "\n";
    for (const auto& delta : equipment.bonuses)
      out += "    bonus " + delta.attribute.canonical() + " " + std::to_string(delta.amount) + "\n";
    out += "  end\n";
  }
  for (const auto& character : definition.characters)
  {
    out += "  character " + character.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, character.label);
    out.push_back('\n');
    for (const auto& delta : character.attributes)
      out += "    attribute " + delta.attribute.canonical() + " " + std::to_string(delta.amount) + "\n";
    for (const auto& action : character.actions)
      out += "    action " + action.canonical() + "\n";
    for (const auto& equipment : character.equipment)
      out += "    equipment " + equipment.canonical() + "\n";
    for (const auto& slot : character.equipment_slots)
      out += "    slot " + slot + "\n";
    for (const auto& tag : character.tags)
      out += "    tag " + tag + "\n";
    out += "  end\n";
  }
  for (const auto& encounter : definition.encounters)
  {
    out += "  encounter " + encounter.id.canonical() + "\n";
    out += "    label ";
    append_quoted(out, encounter.label);
    out.push_back('\n');
    for (const auto& participant : encounter.participants)
    {
      out += "    participant " + participant.slot + " " + participant.character.canonical() + " " + participant.team +
             " " + ct::content::to_string(participant.controller) + " " + std::to_string(participant.x) + " " +
             std::to_string(participant.y) + "\n";
      for (const auto& equipment : participant.equipment)
        out += "    equip " + equipment.canonical() + "\n";
    }
    for (const auto& reward : encounter.rewards)
      out += "    reward " + reward.token + " " + reward.counter.target.canonical() + " " +
             std::to_string(reward.base) + (reward.progression ? " progress\n" : "\n");
    for (const auto& consequence : encounter.consequences)
      out += "    consequence " + consequence.token + " " + consequence.flag.target.canonical() + " " +
             (consequence.value ? "true\n" : "false\n");
    out += "  end\n";
  }
  return core::Status::ok();
}
