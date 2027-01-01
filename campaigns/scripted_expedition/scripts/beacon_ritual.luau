-- Actor-scoped ritual event: inspects its actor, waits on the host clock and commits state.
local supplies_id = "scripted.expedition:campaign.counter/supplies"
local ritual_flag = "scripted.expedition:campaign.flag/ritual_complete"
local blessed_flag = "scripted.expedition:campaign.flag/actor_blessed"

function beacon_ritual()
  local actor = host.actor()
  local before = host.counter(supplies_id)
  local started = host.time()
  host.wait(2)
  local roll = host.random(4)
  local resumed = host.time()
  local after = before + 1
  if after > 10 then
    after = 10
  end
  host.set_counter(supplies_id, after)
  host.set_flag(ritual_flag, true)
  host.set_flag(blessed_flag, actor.tag > 0 and actor.value >= 0 and resumed > started and roll >= 0)
  if not host.flag(ritual_flag) then
    error("ritual flag did not commit")
  end
end
