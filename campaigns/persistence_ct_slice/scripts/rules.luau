-- Pure capability-mediated rule hooks for the synthetic readiness profile.
-- The script has no engine handles, filesystem, OS access or RNG.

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

function initialize(input)
  return math.floor(input.a_speed / 2)
end

function attribute_final(input)
  local name = token(input.attribute)
  if name == "speed" then
    return math.floor((input.base - 10) / 5)
  end
  return 0
end

function action_eligible(input)
  local name = token(input.action)
  if name == "lunge" then
    return input.a_speed >= 10
  end
  if name == "mend" then
    return input.a_attack >= 1
  end
  return true
end

function select_targets(input)
  return {input.candidates[1]}
end

function schedule_gain(input)
  return input.a_speed
end

function status_process(input)
  return {}
end

function resolve_action(input)
  local name = token(input.action)
  local out = {}
  if name == "strike" then
    local amount = math.max(1, input.a_attack - math.floor(input.t_defense / 2) + input.roll - 2)
    delta(out, input, "t_", "hp", -amount)
  elseif name == "lunge" then
    local near_bonus = 0
    if math.abs(input.actor_x - input.target_x) <= 2 then
      near_bonus = 3
    end
    local amount = math.max(1, input.a_attack + 2 - math.floor(input.t_defense / 2) + input.roll + near_bonus)
    delta(out, input, "t_", "hp", -amount)
  elseif name == "mend" then
    delta(out, input, "t_", "hp", 8 + math.floor(input.a_attack / 2))
  elseif name == "venom" then
    local amount = math.max(1, 3 + math.floor(input.a_attack / 4) - math.floor(input.t_defense / 4))
    delta(out, input, "t_", "hp", -amount)
  end
  return out
end

function movement_policy(input)
  if math.abs(input.dx) <= 2 and math.abs(input.dy) <= 2 then
    return {input.dx, input.dy}
  end
  return {}
end

function enemy_decision(input)
  return {0, input.candidates[1]}
end

function victory_evaluate(input)
  if input.alive_party <= 0 then
    return "defeat"
  end
  if input.alive_hostiles == 0 then
    return "victory"
  end
  return "continue"
end

function reward_calculate(input)
  return {input.reward_xp, input.reward_gold}
end

function campaign_consequence(_input)
  return {1}
end
