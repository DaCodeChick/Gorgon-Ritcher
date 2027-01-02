// Private authored-content parsing helpers for battle rule profiles.
// Included inside the anonymous namespace of authored_content.cpp after the shared helpers.

Core::Status BattleParseLocalID(const ParserContext& ctx, const Line& line, std::string_view text,
                                std::string_view expectedFamily, CT::Content::ContentID& out)
{
  Core::Status status = CT::Content::ContentID::Parse(text, out, ctx.limits->contentLimits);
  if (!status)
    return Contextualize(std::move(status), ctx.source, line.number);
  if (out.Family().Value() != expectedFamily)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "expected a local identity in family '" + std::string(expectedFamily) + "'");
  return Core::Status::Ok();
}

Core::Status BattleParseRef(const ParserContext& ctx, const Line& line, std::string_view text, std::string_view family,
                            CT::Content::ContentReference& out)
{
  return ReferenceFromID(family, text, out, std::string(ctx.source), line.number, *ctx.limits);
}

Core::Status BattleParseDelta(const ParserContext& ctx, const Line& line, const std::vector<Token>& tokens,
                              std::size_t index, CT::Content::BattleDelta& out)
{
  if (tokens.size() != index + 2)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "expected '<attribute-id> <signed-amount>'");
  if (tokens[index].quoted || tokens[index + 1].quoted)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                      "delta tokens must be unquoted");
  if (Core::Status status =
        BattleParseLocalID(ctx, line, tokens[index].text, CT::Content::BattleAttributeFamily, out.attribute);
      !status)
    return status;
  return ParseI64Field(ctx, line, tokens[index + 1], out.amount);
}

Core::Status ParseBattleAttributeBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleAttributeDefinition value;
  value.id = std::move(id);
  bool hasLabel = false, hasRange = false, hasInitial = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "attribute block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an attribute field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "range")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "range requires '<minimum> <maximum>'");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value.minimum); !status)
        return status;
      if (Core::Status status = ParseI64Field(ctx, line, tokens[2], value.maximum); !status)
        return status;
      hasRange = true;
    }
    else if (keyword == "initial")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "initial requires one integer");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value.initial); !status)
        return status;
      hasInitial = true;
    }
    else if (keyword == "defeat")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "defeat requires true or false");
      if (Core::Status status = ParseBoolField(ctx, line, tokens[1], value.defeatAtMinimum); !status)
        return status;
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown attribute field '" + keyword + "'");
  }
  for (const auto& [present, name] :
       {std::pair{hasLabel, "label"}, std::pair{hasRange, "range"}, std::pair{hasInitial, "initial"}})
    if (!present)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "attribute field '" + std::string(name) + "' is required");
  out.attributes.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleStatusBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                    CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleStatusDefinition value;
  value.id = std::move(id);
  bool hasLabel = false, hasDuration = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "status block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a status field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "duration")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "duration requires one integer");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value.duration); !status)
        return status;
      hasDuration = true;
    }
    else if (keyword == "stacking")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "stacking requires refresh, stack or replace");
      if (tokens[1].text == "refresh")
        value.stacking = CT::Content::BattleStacking::Refresh;
      else if (tokens[1].text == "stack")
        value.stacking = CT::Content::BattleStacking::Stack;
      else if (tokens[1].text == "replace")
        value.stacking = CT::Content::BattleStacking::Replace;
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown stacking policy");
    }
    else if (keyword == "prevents")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "prevents requires true or false");
      if (Core::Status status = ParseBoolField(ctx, line, tokens[1], value.preventsAction); !status)
        return status;
    }
    else if (keyword == "modifier" || keyword == "periodic")
    {
      CT::Content::BattleDelta delta;
      if (Core::Status status = BattleParseDelta(ctx, line, tokens, 1, delta); !status)
        return status;
      (keyword == "modifier" ? value.modifiers : value.periodic).push_back(delta);
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown status field '" + keyword + "'");
  }
  if (!hasLabel || !hasDuration)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "status requires label and duration");
  out.statuses.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleActionBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                    CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleActionDefinition value;
  value.id = std::move(id);
  bool hasLabel = false, hasTarget = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "action block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an action field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "target")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "target requires enemy, ally, self or all_enemies");
      if (tokens[1].text == "enemy")
        value.targetMode = CT::Content::BattleTargetMode::Enemy;
      else if (tokens[1].text == "ally")
        value.targetMode = CT::Content::BattleTargetMode::Ally;
      else if (tokens[1].text == "self")
        value.targetMode = CT::Content::BattleTargetMode::Self;
      else if (tokens[1].text == "all_enemies")
        value.targetMode = CT::Content::BattleTargetMode::AllEnemies;
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown target mode");
      hasTarget = true;
    }
    else if (keyword == "cost" || keyword == "delta")
    {
      CT::Content::BattleDelta delta;
      if (Core::Status status = BattleParseDelta(ctx, line, tokens, 1, delta); !status)
        return status;
      (keyword == "cost" ? value.costs : value.baseDeltas).push_back(delta);
    }
    else if (keyword == "status")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "status requires '<status-id> <turns>'");
      CT::Content::ContentID statusID;
      if (Core::Status status =
            BattleParseLocalID(ctx, line, tokens[1].text, CT::Content::BattleStatusFamily, statusID);
          !status)
        return status;
      value.appliesStatus = statusID;
      if (Core::Status status = ParseI64Field(ctx, line, tokens[2], value.statusTurns); !status)
        return status;
    }
    else if (keyword == "move")
    {
      if (tokens.size() != 3)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "move requires '<dx> <dy>'");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value.moveDx); !status)
        return status;
      if (Core::Status status = ParseI64Field(ctx, line, tokens[2], value.moveDy); !status)
        return status;
    }
    else if (keyword == "roll")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "roll requires one integer bound");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value.rollBound); !status)
        return status;
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown action field '" + keyword + "'");
  }
  if (!hasLabel || !hasTarget)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "action requires label and target");
  out.actions.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleEquipmentBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleEquipmentDefinition value;
  value.id = std::move(id);
  bool hasLabel = false, hasSlot = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "equipment block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an equipment field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "slot")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "slot requires one token");
      value.slot = tokens[1].text;
      hasSlot = true;
    }
    else if (keyword == "bonus")
    {
      CT::Content::BattleDelta delta;
      if (Core::Status status = BattleParseDelta(ctx, line, tokens, 1, delta); !status)
        return status;
      value.bonuses.push_back(delta);
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown equipment field '" + keyword + "'");
  }
  if (!hasLabel || !hasSlot)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "equipment requires label and slot");
  out.equipment.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleCharacterBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleCharacterDefinition value;
  value.id = std::move(id);
  bool hasLabel = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "character block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a character field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "attribute")
    {
      CT::Content::BattleDelta delta;
      if (Core::Status status = BattleParseDelta(ctx, line, tokens, 1, delta); !status)
        return status;
      value.attributes.push_back(delta);
    }
    else if (keyword == "action" || keyword == "equipment")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "expected one local identity");
      CT::Content::ContentID ref;
      if (Core::Status status = BattleParseLocalID(
            ctx, line, tokens[1].text,
            keyword == "action" ? CT::Content::BattleActionFamily : CT::Content::BattleEquipmentFamily, ref);
          !status)
        return status;
      (keyword == "action" ? value.actions : value.equipment).push_back(ref);
    }
    else if (keyword == "slot" || keyword == "tag")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "expected one token");
      (keyword == "slot" ? value.equipmentSlots : value.tags).push_back(tokens[1].text);
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown character field '" + keyword + "'");
  }
  if (!hasLabel)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "character requires label");
  out.characters.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleEncounterBlock(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  CT::Content::BattleEncounterDefinition value;
  value.id = std::move(id);
  bool hasLabel = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "encounter block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected an encounter field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "label requires a quoted string");
      value.label = tokens[1].text;
      hasLabel = true;
    }
    else if (keyword == "participant")
    {
      if (tokens.size() != 7)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "participant requires '<slot> <character-id> <team> <manual|enemy> <x> <y>'");
      for (std::size_t tokenIndex = 1; tokenIndex < tokens.size(); ++tokenIndex)
        if (tokens[tokenIndex].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "participant tokens must be unquoted");
      CT::Content::BattleEncounterParticipant participant;
      participant.slot = tokens[1].text;
      if (Core::Status status =
            BattleParseLocalID(ctx, line, tokens[2].text, CT::Content::BattleCharacterFamily, participant.character);
          !status)
        return status;
      participant.team = tokens[3].text;
      if (tokens[4].text == "manual")
        participant.controller = CT::Content::BattleController::Manual;
      else if (tokens[4].text == "enemy")
        participant.controller = CT::Content::BattleController::Enemy;
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "participant controller must be manual or enemy");
      if (Core::Status status = ParseI64Field(ctx, line, tokens[5], participant.x); !status)
        return status;
      if (Core::Status status = ParseI64Field(ctx, line, tokens[6], participant.y); !status)
        return status;
      value.participants.push_back(std::move(participant));
    }
    else if (keyword == "equip")
    {
      if (tokens.size() != 2 || tokens[1].quoted || value.participants.empty())
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "equip requires one equipment identity after a participant");
      CT::Content::ContentID equipmentID;
      if (Core::Status status =
            BattleParseLocalID(ctx, line, tokens[1].text, CT::Content::BattleEquipmentFamily, equipmentID);
          !status)
        return status;
      value.participants.back().equipment.push_back(equipmentID);
    }
    else if (keyword == "reward" || keyword == "consequence")
    {
      if (keyword == "reward" ? (tokens.size() != 4 && tokens.size() != 5) : tokens.size() != 4)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "expected '<token> <reference> <value>'");
      for (std::size_t tokenIndex = 1; tokenIndex < tokens.size(); ++tokenIndex)
        if (tokens[tokenIndex].quoted)
          return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                            "tokens must be unquoted");
      if (keyword == "reward")
      {
        CT::Content::BattleRewardDefinition reward;
        reward.token = tokens[1].text;
        if (Core::Status status =
              BattleParseRef(ctx, line, tokens[2].text, CT::Content::CampaignCounterFamily, reward.counter);
            !status)
          return status;
        if (Core::Status status = ParseI64Field(ctx, line, tokens[3], reward.base); !status)
          return status;
        if (tokens.size() == 5)
        {
          if (tokens[4].quoted || tokens[4].text != "progress")
            return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                              "optional reward flag must be 'progress'");
          reward.progression = true;
        }
        value.rewards.push_back(std::move(reward));
      }
      else
      {
        CT::Content::BattleConsequenceDefinition consequence;
        consequence.token = tokens[1].text;
        if (Core::Status status =
              BattleParseRef(ctx, line, tokens[2].text, CT::Content::CampaignFlagFamily, consequence.flag);
            !status)
          return status;
        if (Core::Status status = ParseBoolField(ctx, line, tokens[3], consequence.value); !status)
          return status;
        value.consequences.push_back(std::move(consequence));
      }
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown encounter field '" + keyword + "'");
  }
  if (!hasLabel)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "encounter requires label");
  out.encounters.push_back(std::move(value));
  return Core::Status::Ok();
}

Core::Status ParseBattleProfilePayload(const ParserContext& ctx, std::size_t& index, std::size_t headerLine,
                                       CT::Content::ContentID id, CT::Content::BattleProfileDefinition& out)
{
  out.id = std::move(id);
  bool hasLabel = false, hasVersion = false, hasScript = false, hasScheduling = false;
  bool hasProvider = false;
  while (true)
  {
    if (index >= ctx.lines->size())
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                        "battle profile block is missing terminating 'end'");
    const Line& line = (*ctx.lines)[index];
    std::vector<Token> tokens;
    if (Core::Status status = ReadFieldTokens(ctx, line, tokens); !status)
      return status;
    ++index;
    if (tokens.size() == 1 && !tokens[0].quoted && tokens[0].text == "end")
      break;
    if (tokens.empty() || tokens[0].quoted)
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_format", ctx.source, line.number,
                        "expected a battle profile field");
    const std::string& keyword = tokens[0].text;
    if (keyword == "label" || keyword == "description")
    {
      if (tokens.size() != 2 || !tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          keyword + " requires a quoted string");
      (keyword == "label" ? out.label : out.description) = tokens[1].text;
      hasLabel = hasLabel || keyword == "label";
    }
    else if (keyword == "version")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "version requires one positive integer");
      std::uint32_t value = 0;
      std::string error;
      Core::Status status = ParsePositiveU32Field(ctx, line, tokens[1], value);
      if (!status)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          error);
      out.providerVersion = value;
      hasVersion = true;
    }
    else if (keyword == "script")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "script requires one content reference");
      if (Core::Status status =
            BattleParseRef(ctx, line, tokens[1].text, CT::Content::ScriptDefinitionFamily, out.script);
          !status)
        return status;
      hasScript = true;
    }
    else if (keyword == "provider")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "provider requires one token");
      out.providerTag = tokens[1].text;
      hasProvider = true;
    }
    else if (keyword == "player_team")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "player_team requires one token");
      out.playerTeam = tokens[1].text;
    }
    else if (keyword == "scheduling")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "scheduling requires atb or round");
      if (tokens[1].text == "atb")
        out.scheduling = CT::Content::BattleScheduling::ATB;
      else if (tokens[1].text == "round")
        out.scheduling = CT::Content::BattleScheduling::Round;
      else
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "unknown scheduling policy");
      hasScheduling = true;
    }
    else if (keyword == "ready_threshold" || keyword == "ready_reset" || keyword == "initial_readiness" ||
             keyword == "progression_xp_per_level")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          keyword + " requires one integer");
      std::int64_t value = 0;
      if (Core::Status status = ParseI64Field(ctx, line, tokens[1], value); !status)
        return status;
      if (keyword == "ready_threshold")
        out.readyThreshold = value;
      else if (keyword == "ready_reset")
        out.readyReset = value;
      else if (keyword == "initial_readiness")
        out.initialReadiness = value;
      else
        out.progressionXpPerLevel = value;
    }
    else if (keyword == "party_max_active")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "party_max_active requires one positive integer");
      std::string error;
      Core::Status status = ParsePositiveU32Field(ctx, line, tokens[1], out.partyMaxActive);
      if (!status)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          error);
    }
    else if (keyword == "progression_attribute")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "progression_attribute requires one local identity");
      if (Core::Status status =
            BattleParseLocalID(ctx, line, tokens[1].text, CT::Content::BattleAttributeFamily, out.progressionAttribute);
          !status)
        return status;
    }
    else if (keyword == "hook")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "hook requires '<hook-name> <function>'");
      out.hooks.push_back(CT::Content::BattleHookBinding{tokens[1].text, tokens[2].text});
    }
    else if (keyword == "outcome")
    {
      if (tokens.size() != 3 || tokens[1].quoted || tokens[2].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          "outcome requires '<token> <true|false>'");
      CT::Content::BattleOutcomeDefinition outcome;
      outcome.token = tokens[1].text;
      if (Core::Status status = ParseBoolField(ctx, line, tokens[2], outcome.success); !status)
        return status;
      out.outcomes.push_back(std::move(outcome));
    }
    else if (keyword == "attribute" || keyword == "status" || keyword == "action" || keyword == "equipment" ||
             keyword == "character" || keyword == "encounter")
    {
      if (tokens.size() != 2 || tokens[1].quoted)
        return ParseError(Core::ErrorCategory::MalformedInput, "content_io.invalid_field", ctx.source, line.number,
                          keyword + " requires one local identity");
      std::string_view family = CT::Content::BattleAttributeFamily;
      if (keyword == "status")
        family = CT::Content::BattleStatusFamily;
      else if (keyword == "action")
        family = CT::Content::BattleActionFamily;
      else if (keyword == "equipment")
        family = CT::Content::BattleEquipmentFamily;
      else if (keyword == "character")
        family = CT::Content::BattleCharacterFamily;
      else if (keyword == "encounter")
        family = CT::Content::BattleEncounterFamily;
      CT::Content::ContentID childID;
      if (Core::Status status = BattleParseLocalID(ctx, line, tokens[1].text, family, childID); !status)
        return status;
      Core::Status status = Core::Status::Ok();
      if (keyword == "attribute")
        status = ParseBattleAttributeBlock(ctx, index, line.number, childID, out);
      else if (keyword == "status")
        status = ParseBattleStatusBlock(ctx, index, line.number, childID, out);
      else if (keyword == "action")
        status = ParseBattleActionBlock(ctx, index, line.number, childID, out);
      else if (keyword == "equipment")
        status = ParseBattleEquipmentBlock(ctx, index, line.number, childID, out);
      else if (keyword == "character")
        status = ParseBattleCharacterBlock(ctx, index, line.number, childID, out);
      else
        status = ParseBattleEncounterBlock(ctx, index, line.number, childID, out);
      if (!status)
        return status;
    }
    else
      return ParseError(Core::ErrorCategory::MalformedInput, "content_io.unknown_construct", ctx.source, line.number,
                        "unknown battle profile field '" + keyword + "'");
  }
  if (!hasLabel || !hasVersion || !hasScript || !hasProvider || !hasScheduling)
    return ParseError(Core::ErrorCategory::MalformedInput, "content_io.missing_field", ctx.source, headerLine,
                      "battle profile requires label, version, script, provider and scheduling");
  return Core::Status::Ok();
}
