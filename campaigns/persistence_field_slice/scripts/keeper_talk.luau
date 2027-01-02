-- Actor-scoped yielding interaction: reads place and actor presence after one wait.
local shrine_flag = "field.slice:campaign.flag/shrine_visited"
local absent_flag = "field.slice:campaign.flag/guide_absent"

function keeper_talk()
  local started = host.time()
  host.wait(1)
  local place = host.field.place()
  local bell_present = host.field.object_present("bell")
  host.set_flag(shrine_flag, place == "shrine" and host.time() > started and bell_present)
  if not host.field.actor_present("guide") then
    host.set_flag(absent_flag, true)
  end
end
