-- Actor-scoped yielding object interaction: waits two ticks before checking object presence.
local bell_flag = "field.slice:campaign.flag/bell_rung"

function bell_ring()
  local started = host.time()
  host.wait(2)
  host.set_flag(bell_flag, host.time() > started and host.field.object_present("bell"))
end
