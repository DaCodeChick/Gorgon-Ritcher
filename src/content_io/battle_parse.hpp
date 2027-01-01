// Private authored-content parsing helpers for battle rule profiles.
// Included inside the anonymous namespace of authored_content.cpp after the shared helpers.

core::Status battle_parse_u32_positive(const Token& token, std::uint32_t& out, std::string& error)
{
  std::int64_t value = 0;
  if (!parse_i64(token, value, error))
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_field", error);
  if (value < 1 || value > std::numeric_limits<std::uint32_t>::max())
  {
    error = "expected a positive 32-bit integer";
    return core::Status::error(core::ErrorCategory::malformed_input, "content_io.invalid_field", error);
  }
  out = static_cast<std::uint32_t>(value);
  return core::Status::ok();
}

core::Status battle_parse_local_id(const ParserContext& ctx, const Line& line, std::string_view text,
                                   std::string_view expected_family, ct::content::ContentId& out)
{
  core::Status status = ct::content::ContentId::parse(text, out, ctx.limits->content_limits);
  if (!status)
    return contextualize(std::move(status), ctx.source, line.number);
  if (out.family().value() != expected_family)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       "expected a local identity in family '" + std::string(expected_family) + "'");
  return core::Status::ok();
}

core::Status battle_parse_ref(const ParserContext& ctx, const Line& line, std::string_view text,
                              std::string_view family, ct::content::ContentReference& out)
{
  return reference_from_id(family, text, out, std::string(ctx.source), line.number, *ctx.limits);
}

core::Status battle_parse_i64(const ParserContext& ctx, const Line& line, const Token& token, std::int64_t& out)
{
  std::string error;
  if (!parse_i64(token, out, error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       error);
  return core::Status::ok();
}

core::Status battle_parse_bool(const ParserContext& ctx, const Line& line, const Token& token, bool& out)
{
  std::string error;
  if (!parse_bool_token(token, out, error))
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       error);
  return core::Status::ok();
}

core::Status battle_parse_delta(const ParserContext& ctx, const Line& line, const std::vector<Token>& tokens,
                                std::size_t index, ct::content::BattleDelta& out)
{
  if (tokens.size() != index + 2)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       "expected '<attribute-id> <signed-amount>'");
  if (tokens[index].quoted || tokens[index + 1].quoted)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                       "delta tokens must be unquoted");
  if (core::Status status =
        battle_parse_local_id(ctx, line, tokens[index].text, ct::content::kBattleAttributeFamily, out.attribute);
      !status)
    return status;
  return battle_parse_i64(ctx, line, tokens[index + 1], out.amount);
}

core::Status parse_battle_attribute_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleAttributeDefinition value;
  value.id = std::move(id);
  bool has_label = false, has_range = false, has_initial = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "attribute block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an attribute field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "range")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "range requires '<minimum> <maximum>'");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value.minimum); !status)
        return status;
      if (core::Status status = battle_parse_i64(ctx, line, tokens[2], value.maximum); !status)
        return status;
      has_range = true;
    }
    else if (keyword == "initial")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "initial requires one integer");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value.initial); !status)
        return status;
      has_initial = true;
    }
    else if (keyword == "defeat")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "defeat requires true or false");
      if (core::Status status = battle_parse_bool(ctx, line, tokens[1], value.defeat_at_minimum); !status)
        return status;
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown attribute field '" + keyword + "'");
  }
  for (const auto& [present, name] :
       {std::pair{has_label, "label"}, std::pair{has_range, "range"}, std::pair{has_initial, "initial"}})
    if (!present)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "attribute field '" + std::string(name) + "' is required");
  out.attributes.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_status_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                       ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleStatusDefinition value;
  value.id = std::move(id);
  bool has_label = false, has_duration = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "status block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a status field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "duration")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "duration requires one integer");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value.duration); !status)
        return status;
      has_duration = true;
    }
    else if (keyword == "stacking")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "stacking requires refresh, stack or replace");
      if (tokens[1].text == "refresh")
        value.stacking = ct::content::BattleStacking::refresh;
      else if (tokens[1].text == "stack")
        value.stacking = ct::content::BattleStacking::stack;
      else if (tokens[1].text == "replace")
        value.stacking = ct::content::BattleStacking::replace;
      else
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown stacking policy");
    }
    else if (keyword == "prevents")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "prevents requires true or false");
      if (core::Status status = battle_parse_bool(ctx, line, tokens[1], value.prevents_action); !status)
        return status;
    }
    else if (keyword == "modifier" || keyword == "periodic")
    {
      ct::content::BattleDelta delta;
      if (core::Status status = battle_parse_delta(ctx, line, tokens, 1, delta); !status)
        return status;
      (keyword == "modifier" ? value.modifiers : value.periodic).push_back(delta);
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown status field '" + keyword + "'");
  }
  if (!has_label || !has_duration)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "status requires label and duration");
  out.statuses.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_action_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                       ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleActionDefinition value;
  value.id = std::move(id);
  bool has_label = false, has_target = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "action block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an action field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "target")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "target requires enemy, ally, self or all_enemies");
      if (tokens[1].text == "enemy")
        value.target_mode = ct::content::BattleTargetMode::enemy;
      else if (tokens[1].text == "ally")
        value.target_mode = ct::content::BattleTargetMode::ally;
      else if (tokens[1].text == "self")
        value.target_mode = ct::content::BattleTargetMode::self;
      else if (tokens[1].text == "all_enemies")
        value.target_mode = ct::content::BattleTargetMode::all_enemies;
      else
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown target mode");
      has_target = true;
    }
    else if (keyword == "cost" || keyword == "delta")
    {
      ct::content::BattleDelta delta;
      if (core::Status status = battle_parse_delta(ctx, line, tokens, 1, delta); !status)
        return status;
      (keyword == "cost" ? value.costs : value.base_deltas).push_back(delta);
    }
    else if (keyword == "status")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "status requires '<status-id> <turns>'");
      ct::content::ContentId status_id;
      if (core::Status status =
            battle_parse_local_id(ctx, line, tokens[1].text, ct::content::kBattleStatusFamily, status_id);
          !status)
        return status;
      value.applies_status = status_id;
      if (core::Status status = battle_parse_i64(ctx, line, tokens[2], value.status_turns); !status)
        return status;
    }
    else if (keyword == "move")
    {
      if (tokens.size() != 3)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "move requires '<dx> <dy>'");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value.move_dx); !status)
        return status;
      if (core::Status status = battle_parse_i64(ctx, line, tokens[2], value.move_dy); !status)
        return status;
    }
    else if (keyword == "roll")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "roll requires one integer bound");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value.roll_bound); !status)
        return status;
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown action field '" + keyword + "'");
  }
  if (!has_label || !has_target)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "action requires label and target");
  out.actions.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_equipment_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleEquipmentDefinition value;
  value.id = std::move(id);
  bool has_label = false, has_slot = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "equipment block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an equipment field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "slot")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "slot requires one token");
      value.slot = tokens[1].text;
      has_slot = true;
    }
    else if (keyword == "bonus")
    {
      ct::content::BattleDelta delta;
      if (core::Status status = battle_parse_delta(ctx, line, tokens, 1, delta); !status)
        return status;
      value.bonuses.push_back(delta);
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown equipment field '" + keyword + "'");
  }
  if (!has_label || !has_slot)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "equipment requires label and slot");
  out.equipment.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_character_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleCharacterDefinition value;
  value.id = std::move(id);
  bool has_label = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "character block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a character field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "attribute")
    {
      ct::content::BattleDelta delta;
      if (core::Status status = battle_parse_delta(ctx, line, tokens, 1, delta); !status)
        return status;
      value.attributes.push_back(delta);
    }
    else if (keyword == "action" || keyword == "equipment")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "expected one local identity");
      ct::content::ContentId ref;
      if (core::Status status = battle_parse_local_id(
            ctx, line, tokens[1].text,
            keyword == "action" ? ct::content::kBattleActionFamily : ct::content::kBattleEquipmentFamily, ref);
          !status)
        return status;
      (keyword == "action" ? value.actions : value.equipment).push_back(ref);
    }
    else if (keyword == "slot" || keyword == "tag")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "expected one token");
      (keyword == "slot" ? value.equipment_slots : value.tags).push_back(tokens[1].text);
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown character field '" + keyword + "'");
  }
  if (!has_label)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "character requires label");
  out.characters.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_encounter_block(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  ct::content::BattleEncounterDefinition value;
  value.id = std::move(id);
  bool has_label = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "encounter block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected an encounter field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "label requires a quoted string");
      value.label = tokens[1].text;
      has_label = true;
    }
    else if (keyword == "participant")
    {
      if (tokens.size() != 7)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "participant requires '<slot> <character-id> <team> <manual|enemy> <x> <y>'");
      for (std::size_t token_index = 1; token_index < tokens.size(); ++token_index)
        if (tokens[token_index].quoted)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "participant tokens must be unquoted");
      ct::content::BattleEncounterParticipant participant;
      participant.slot = tokens[1].text;
      if (core::Status status = battle_parse_local_id(ctx, line, tokens[2].text, ct::content::kBattleCharacterFamily,
                                                      participant.character);
          !status)
        return status;
      participant.team = tokens[3].text;
      if (tokens[4].text == "manual")
        participant.controller = ct::content::BattleController::manual;
      else if (tokens[4].text == "enemy")
        participant.controller = ct::content::BattleController::enemy;
      else
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "participant controller must be manual or enemy");
      if (core::Status status = battle_parse_i64(ctx, line, tokens[5], participant.x); !status)
        return status;
      if (core::Status status = battle_parse_i64(ctx, line, tokens[6], participant.y); !status)
        return status;
      value.participants.push_back(std::move(participant));
    }
    else if (keyword == "equip")
    {
      if (tokens.size() != 2 || tokens[1].quoted || value.participants.empty())
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "equip requires one equipment identity after a participant");
      ct::content::ContentId equipment_id;
      if (core::Status status =
            battle_parse_local_id(ctx, line, tokens[1].text, ct::content::kBattleEquipmentFamily, equipment_id);
          !status)
        return status;
      value.participants.back().equipment.push_back(equipment_id);
    }
    else if (keyword == "reward" || keyword == "consequence")
    {
      if (keyword == "reward" ? (tokens.size() != 4 && tokens.size() != 5) : tokens.size() != 4)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "expected '<token> <reference> <value>'");
      for (std::size_t token_index = 1; token_index < tokens.size(); ++token_index)
        if (tokens[token_index].quoted)
          return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                             "tokens must be unquoted");
      if (keyword == "reward")
      {
        ct::content::BattleRewardDefinition reward;
        reward.token = tokens[1].text;
        if (core::Status status =
              battle_parse_ref(ctx, line, tokens[2].text, ct::content::kCampaignCounterFamily, reward.counter);
            !status)
          return status;
        if (core::Status status = battle_parse_i64(ctx, line, tokens[3], reward.base); !status)
          return status;
        if (tokens.size() == 5)
        {
          if (tokens[4].quoted || tokens[4].text != "progress")
            return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source,
                               line.number, "optional reward flag must be 'progress'");
          reward.progression = true;
        }
        value.rewards.push_back(std::move(reward));
      }
      else
      {
        ct::content::BattleConsequenceDefinition consequence;
        consequence.token = tokens[1].text;
        if (core::Status status =
              battle_parse_ref(ctx, line, tokens[2].text, ct::content::kCampaignFlagFamily, consequence.flag);
            !status)
          return status;
        if (core::Status status = battle_parse_bool(ctx, line, tokens[3], consequence.value); !status)
          return status;
        value.consequences.push_back(std::move(consequence));
      }
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown encounter field '" + keyword + "'");
  }
  if (!has_label)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "encounter requires label");
  out.encounters.push_back(std::move(value));
  return core::Status::ok();
}

core::Status parse_battle_profile_payload(const ParserContext& ctx, std::size_t& index, std::size_t header_line,
                                          ct::content::ContentId id, ct::content::BattleProfileDefinition& out)
{
  out.id = std::move(id);
  bool has_label = false, has_version = false, has_script = false, has_scheduling = false;
  bool has_provider = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                         "battle profile block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (core::Status status = read_field_tokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_format", ctx.source, line.number,
                         "expected a battle profile field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           keyword + " requires a quoted string");
      (keyword == "label" ? out.label : out.description) = tokens[1].text;
      has_label = has_label || keyword == "label";
    }
    else if (keyword == "version")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "version requires one positive integer");
      std::uint32_t value = 0;
      std::string error;
      core::Status status = battle_parse_u32_positive(tokens[1], value, error);
      if (!status)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           error);
      out.provider_version = value;
      has_version = true;
    }
    else if (keyword == "script")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "script requires one content reference");
      if (core::Status status =
            battle_parse_ref(ctx, line, tokens[1].text, ct::content::kScriptDefinitionFamily, out.script);
          !status)
        return status;
      has_script = true;
    }
    else if (keyword == "provider")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "provider requires one token");
      out.provider_tag = tokens[1].text;
      has_provider = true;
    }
    else if (keyword == "player_team")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "player_team requires one token");
      out.player_team = tokens[1].text;
    }
    else if (keyword == "scheduling")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "scheduling requires atb or round");
      if (tokens[1].text == "atb")
        out.scheduling = ct::content::BattleScheduling::atb;
      else if (tokens[1].text == "round")
        out.scheduling = ct::content::BattleScheduling::round;
      else
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "unknown scheduling policy");
      has_scheduling = true;
    }
    else if (keyword == "ready_threshold" || keyword == "ready_reset" || keyword == "initial_readiness" ||
             keyword == "progression_xp_per_level")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           keyword + " requires one integer");
      std::int64_t value = 0;
      if (core::Status status = battle_parse_i64(ctx, line, tokens[1], value); !status)
        return status;
      if (keyword == "ready_threshold")
        out.ready_threshold = value;
      else if (keyword == "ready_reset")
        out.ready_reset = value;
      else if (keyword == "initial_readiness")
        out.initial_readiness = value;
      else
        out.progression_xp_per_level = value;
    }
    else if (keyword == "party_max_active")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "party_max_active requires one positive integer");
      std::string error;
      core::Status status = battle_parse_u32_positive(tokens[1], out.party_max_active, error);
      if (!status)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           error);
    }
    else if (keyword == "progression_attribute")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "progression_attribute requires one local identity");
      if (core::Status status = battle_parse_local_id(ctx, line, tokens[1].text, ct::content::kBattleAttributeFamily,
                                                      out.progression_attribute);
          !status)
        return status;
    }
    else if (keyword == "hook")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "hook requires '<hook-name> <function>'");
      out.hooks.push_back(ct::content::BattleHookBinding{tokens[1].text, tokens[2].text});
    }
    else if (keyword == "outcome")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           "outcome requires '<token> <true|false>'");
      ct::content::BattleOutcomeDefinition outcome;
      outcome.token = tokens[1].text;
      if (core::Status status = battle_parse_bool(ctx, line, tokens[2], outcome.success); !status)
        return status;
      out.outcomes.push_back(std::move(outcome));
    }
    else if (keyword == "attribute" || keyword == "status" || keyword == "action" || keyword == "equipment" ||
             keyword == "character" || keyword == "encounter")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return parse_error(core::ErrorCategory::malformed_input, "content_io.invalid_field", ctx.source, line.number,
                           keyword + " requires one local identity");
      std::string_view family = ct::content::kBattleAttributeFamily;
      if (keyword == "status")
        family = ct::content::kBattleStatusFamily;
      else if (keyword == "action")
        family = ct::content::kBattleActionFamily;
      else if (keyword == "equipment")
        family = ct::content::kBattleEquipmentFamily;
      else if (keyword == "character")
        family = ct::content::kBattleCharacterFamily;
      else if (keyword == "encounter")
        family = ct::content::kBattleEncounterFamily;
      ct::content::ContentId child_id;
      if (core::Status status = battle_parse_local_id(ctx, line, tokens[1].text, family, child_id); !status)
        return status;
      core::Status status = core::Status::ok();
      if (keyword == "attribute")
        status = parse_battle_attribute_block(ctx, index, line.number, child_id, out);
      else if (keyword == "status")
        status = parse_battle_status_block(ctx, index, line.number, child_id, out);
      else if (keyword == "action")
        status = parse_battle_action_block(ctx, index, line.number, child_id, out);
      else if (keyword == "equipment")
        status = parse_battle_equipment_block(ctx, index, line.number, child_id, out);
      else if (keyword == "character")
        status = parse_battle_character_block(ctx, index, line.number, child_id, out);
      else
        status = parse_battle_encounter_block(ctx, index, line.number, child_id, out);
      if (!status)
        return status;
    }
    else
      return parse_error(core::ErrorCategory::malformed_input, "content_io.unknown_construct", ctx.source, line.number,
                         "unknown battle profile field '" + keyword + "'");
  }
  if (!has_label || !has_version || !has_script || !has_provider || !has_scheduling)
    return parse_error(core::ErrorCategory::malformed_input, "content_io.missing_field", ctx.source, header_line,
                       "battle profile requires label, version, script, provider and scheduling");
  return core::Status::ok();
}
