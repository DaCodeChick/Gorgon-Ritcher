-- Reads campaign state and requests one nested host-mediated event invocation.
function echo_parent()
  local supplies = host.counter("scripted.expedition:campaign.counter/supplies")
  host.emit("scripted_echo_child")
  return supplies
end
