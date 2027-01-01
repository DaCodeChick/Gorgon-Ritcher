-- Nested event: commits an authorized campaign flag mutation.
function echo_child()
  host.set_flag("scripted.expedition:campaign.flag/echo_seen", true)
end
