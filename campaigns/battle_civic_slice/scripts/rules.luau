-- Pure capability-mediated rule hooks for the synthetic round-initiative profile.

function rules_main(_input)
  return 0
end

local function token(id)
  return string.match(id, "/([^/]+)$") or id
end

local function delta(out, input, prefix, name, amount)
  local index = input[prefix .. "i_" .. name]
  if index ~= nil and amount ~= 0 then
    table.insert(out, index)
    table.insert(out, amount)
  end
end

function initialize(_input)
  return 0
end

function attribute_final(input)
  if token(input.attribute) == "poise" then
    return math.floor(input.a_rank / 2)
  end
  return 0
end

function action_eligible(input)
  local name = token(input.action)
  if name == "rally" then
    return input.a_wit >= 6
  end
  if name == "sabotage" then
    return input.a_resolve >= 2
  end
  return true
end

function select_targets(input)
  return {input.candidates[#input.candidates]}
end

function schedule_gain(input)
  return input.a_wit + input.a_poise
end

function status_process(input)
  local out = {}
  if token(input.status) == "doubt" then
    delta(out, input, "", "focus", -1)
  end
  return out
end

function resolve_action(input)
  local name = token(input.action)
  local out = {}
  if name == "debate" then
    local amount = math.max(2, input.a_wit + input.roll - math.floor(input.t_poise / 2))
    delta(out, input, "t_", "vitality", -amount)
  elseif name == "sabotage" then
    local amount = math.max(2, input.a_resolve + 2 - math.floor(input.t_wit / 3))
    delta(out, input, "t_", "vitality", -amount)
  elseif name == "rally" then
    delta(out, input, "t_", "vitality", 4 + math.floor(input.a_wit / 3))
  end
  return out
end

function movement_policy(input)
  if input.dx == 0 and math.abs(input.dy) <= 1 then
    return {input.dx, input.dy}
  end
  return {}
end

function enemy_decision(input)
  return {0, input.candidates[#input.candidates]}
end

function victory_evaluate(input)
  if input.alive_crew <= 0 then
    return "walkout"
  end
  if input.alive_opposition == 0 then
    return "passed"
  end
  return "continue"
end

function reward_calculate(input)
  return {input.reward_standing + input.alive_crew}
end

function campaign_consequence(_input)
  return {1}
end
