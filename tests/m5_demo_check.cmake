if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()
if(NOT DEFINED CT_CAMPAIGN_ROOT)
  message(FATAL_ERROR "CT_CAMPAIGN_ROOT must name the scripted campaign directory")
endif()

function(run_campaign out_var root)
  execute_process(
    COMMAND "${CT_HEADLESS}" --campaign-root "${root}"
      --campaign-id "scripted.expedition:campaign.definition/expedition" --seed 42
      --grant "scripted.expedition:script.definition/beacon_ritual=state.read,state.write,actor.inspect,rng.draw,wait.request,time.read"
      --grant "scripted.expedition:script.definition/tide_probe=state.read"
      --grant "scripted.expedition:script.definition/echo_parent=state.read,event.emit"
      --grant "scripted.expedition:script.definition/echo_child=state.write"
      --event scripted_denied --event scripted_fault --event-actor scripted_ritual --event scripted_echo
      --advance 1 --input scout --advance 1 --advance 1 --input pack --dump-trace
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "M5 scripted headless run failed (${result}): ${error}")
  endif()
  if(NOT error STREQUAL "")
    message(FATAL_ERROR "M5 scripted headless run wrote unexpected standard error: ${error}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

function(require_text text needle)
  string(FIND "${text}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M5 scripted headless output is missing '${needle}':\n${text}")
  endif()
endfunction()

run_campaign(first "${CT_CAMPAIGN_ROOT}")
run_campaign(second "${CT_CAMPAIGN_ROOT}")
if(NOT first STREQUAL second)
  message(FATAL_ERROR "M5 scripted headless output differs between identical runs")
endif()

foreach(needle
    "event=scripted_denied context=1 result=accepted"
    "event=scripted_fault context=2 result=accepted"
    "event=scripted_ritual context=3 result=accepted"
    "event=scripted_echo context=4 result=accepted"
    "event_context id=1 state=failed trigger=scripted_denied"
    "diagnostic_code=capability.denied diagnostic_line=3"
    "event_context id=2 state=failed trigger=scripted_fault"
    "diagnostic_code=script.runtime_error diagnostic_line=3"
    "event_context id=3 state=completed trigger=scripted_ritual"
    "actor_scope=1 capabilities=63 resumes=2 host_calls=10"
    "event_context id=4 state=completed trigger=scripted_echo"
    "event_context id=5 state=completed trigger=scripted_echo_child"
    "campaign_state counter=scripted.expedition:campaign.counter/supplies value=5"
    "campaign_state flag=scripted.expedition:campaign.flag/actor_blessed value=1"
    "campaign_state flag=scripted.expedition:campaign.flag/echo_seen value=1"
    "campaign_state flag=scripted.expedition:campaign.flag/ritual_complete value=1"
    "campaign_state flag=scripted.expedition:campaign.flag/scouted value=1"
    "transitions=2 accepted_inputs=2 refused_inputs=0"
    "lifecycle=active"
    "host_operation"
    "context_waiting"
)
  require_text("${first}" "${needle}")
endforeach()

set(edit_root "${CMAKE_CURRENT_BINARY_DIR}/ct_m5_edited_campaign")
file(REMOVE_RECURSE "${edit_root}")
file(MAKE_DIRECTORY "${edit_root}")
file(COPY "${CT_CAMPAIGN_ROOT}/" DESTINATION "${edit_root}")
file(READ "${edit_root}/scripts/beacon_ritual.luau" beacon_text)
string(REPLACE "local after = before + 1" "local after = before + 2" beacon_text "${beacon_text}")
file(WRITE "${edit_root}/scripts/beacon_ritual.luau" "${beacon_text}")
run_campaign(edited "${edit_root}")
require_text("${edited}" "campaign_state counter=scripted.expedition:campaign.counter/supplies value=6")

file(WRITE "${edit_root}/scripts/tide_probe.luau"
  "function tide_probe()\n  host.set_counter(\"scripted.expedition:campaign.counter/supplies\", 9)\nend\n")
run_campaign(edited_denied "${edit_root}")
require_text("${edited_denied}" "event_context id=1 state=failed trigger=scripted_denied")
require_text("${edited_denied}" "diagnostic_code=capability.denied")
require_text("${edited_denied}" "campaign_state counter=scripted.expedition:campaign.counter/supplies value=6")
string(FIND "${edited_denied}" "counter=scripted.expedition:campaign.counter/supplies value=9" unauthorized_position)
if(NOT unauthorized_position EQUAL -1)
  message(FATAL_ERROR "M5 edited script bypassed capability policy")
endif()
file(REMOVE_RECURSE "${edit_root}")

message(STATUS "M5 scripted campaign headless reproducibility check passed")
