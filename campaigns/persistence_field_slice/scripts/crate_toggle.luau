-- Actor-scoped object interaction: toggles scene-local object solidity.
function crate_toggle()
  local solid = host.field.object_solid("crate")
  host.field.set_object_solid("crate", not solid)
end
