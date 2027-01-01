-- Actor-scoped object interaction: state-dependent toggle of persistent object solidity.
local bridge_flag = "field.slice:campaign.flag/bridge_open"

function barrier_toggle()
  local actor = host.actor()
  local solid = host.field.object_solid("barrier")
  host.field.set_object_solid("barrier", not solid)
  host.set_flag(bridge_flag, solid)
  if actor.tag <= 0 then
    error("object interaction requires an object payload")
  end
end
