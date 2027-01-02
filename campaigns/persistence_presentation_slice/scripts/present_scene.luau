-- Campaign-scoped presentation signal emitter using host API version 3.
function present_scene()
  local tick = host.time()
  host.presentation.emit("ui.flash")
  if tick >= 0 then
    host.presentation.emit("focus.help")
  end
end
