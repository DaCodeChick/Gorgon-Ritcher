-- Actor-scoped yielding field interaction: waits two logical ticks, then commits state.
local guide_flag = "field.slice:campaign.flag/guide_spoke"
local keys_id = "field.slice:campaign.counter/keys"

function guide_talk()
  local actor = host.actor()
  local started = host.time()
  host.wait(2)
  local resumed = host.time()
  local open = not host.field.object_solid("barrier")
  host.set_flag(guide_flag, open and resumed > started and actor.tag > 0)
  if open then
    local keys = host.counter(keys_id)
    if keys < 10 then
      keys = keys + 1
    end
    host.set_counter(keys_id, keys)
  end
end
