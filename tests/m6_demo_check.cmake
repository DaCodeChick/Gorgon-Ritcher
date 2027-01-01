if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()
if(NOT DEFINED CT_CAMPAIGN_ROOT)
  message(FATAL_ERROR "CT_CAMPAIGN_ROOT must name the field slice campaign directory")
endif()

function(run_campaign out_var root)
  execute_process(
    COMMAND "${CT_HEADLESS}" --campaign-root "${root}"
      --campaign-id "field.slice:campaign.definition/expedition" --seed 42
      --grant "field.slice:script.definition/guide_talk=field.read,state.read,state.write,actor.inspect,time.read,wait.request"
      --grant "field.slice:script.definition/barrier_toggle=field.read,field.write,state.write,actor.inspect"
      --grant "field.slice:script.definition/crate_toggle=field.read,field.write"
      --grant "field.slice:script.definition/keeper_talk=field.read,state.write,time.read,wait.request"
      --grant "field.slice:script.definition/bell_ring=field.read,state.write,time.read,wait.request"
      --field-move east --field-interact-object crate --field-move east --field-move east
      --field-move north --field-move west --field-move south --field-move south
      --field-move east --field-move east --field-interact-object barrier
      --field-interact-actor guide --advance 1 --advance 1
      --field-interact-actor guide --field-leave-actor guide
      --field-move east --field-move east --field-move east --field-move north --field-move north
      --field-interact-actor keeper --advance 1 --field-interact-object bell --field-leave-object bell
      --field-handover camp 1 1 --field-move east --field-handover shrine 3 1
      --field-handover shrine -1 1 --field-handover shrine 1 1 --dump-trace
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "M6 field headless run failed (${result}): ${error}")
  endif()
  if(NOT error STREQUAL "")
    message(FATAL_ERROR "M6 field headless run wrote unexpected standard error: ${error}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

function(require_text text needle)
  string(FIND "${text}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M6 field headless output is missing '${needle}':\n${text}")
  endif()
endfunction()

run_campaign(first "${CT_CAMPAIGN_ROOT}")
run_campaign(second "${CT_CAMPAIGN_ROOT}")
if(NOT first STREQUAL second)
  message(FATAL_ERROR "M6 field headless output differs between identical runs")
endif()
string(SHA256 digest "${first}")
if(NOT digest STREQUAL "abb4eb7b4972b02b322d2061ce6348f3172c8b904492436ffc8da19b73671c8e")
  message(FATAL_ERROR "M6 field reference output SHA-256 mismatch: ${digest}")
endif()

foreach(needle
    "field_move direction=east result=blocked_object moved=0 transitioned=0 place=camp leader=1,1 facing=east steps=0"
    "field_interact kind=object target=crate result=accepted accepted=1 context=1"
    "field_move direction=east result=blocked_actor moved=0 transitioned=0 place=camp leader=2,1 facing=east steps=1"
    "field_move direction=north result=blocked_tile"
    "field_interact kind=object target=barrier result=accepted accepted=1 context=2"
    "field_interact kind=actor target=guide result=accepted accepted=1 context=3"
    "field_interact kind=actor target=guide result=accepted accepted=1 context=4"
    "field_leave kind=actor target=guide result=removed removed=1 place=camp"
    "field_move direction=north result=transitioned moved=1 transitioned=1 place=shrine leader=1,1 facing=north steps=10"
    "field_interact kind=actor target=keeper result=accepted accepted=1 context=5"
    "field_interact kind=object target=bell result=accepted accepted=1 context=6"
    "field_leave kind=object target=bell result=removed removed=1 place=shrine"
    "field_handover source=shrine destination=camp result=handover transitioned=1 at=1,1"
    "field_move direction=east result=blocked_object moved=0 transitioned=0 place=camp leader=1,1 facing=north steps=10"
    "field_handover source=camp destination=shrine result=blocked_actor transitioned=0 at=3,1"
    "field_handover source=camp destination=shrine result=blocked_boundary transitioned=0 at=-1,1"
    "field_handover source=camp destination=shrine result=handover transitioned=1 at=1,1"
    "event_context id=1 state=completed trigger=field_crate_toggle"
    "event_context id=2 state=completed trigger=field_barrier_toggle"
    "event_context id=3 state=completed trigger=field_guide_talk"
    "event_context id=4 state=invalidated trigger=field_guide_talk"
    "diagnostic_code=actor.invalidated"
    "event_context id=5 state=completed trigger=field_keeper_talk"
    "event_context id=6 state=invalidated trigger=field_bell_ring"
    "campaign_state counter=field.slice:campaign.counter/keys value=1"
    "campaign_state flag=field.slice:campaign.flag/bell_rung value=0"
    "campaign_state flag=field.slice:campaign.flag/bridge_open value=1"
    "campaign_state flag=field.slice:campaign.flag/guide_absent value=1"
    "campaign_state flag=field.slice:campaign.flag/guide_spoke value=1"
    "campaign_state flag=field.slice:campaign.flag/shrine_visited value=1"
    "field_state place=shrine leader=1,1 facing=north steps=10"
    "field_retained_actor id=guide left_play=1"
    "field_retained_object id=barrier solid=0 left_play=0"
    "field_retained_object id=bell solid=0 left_play=1"
    "label=field_interaction:actor:guide"
    "label=field_interaction:object:bell"
    "label=field_passability:blocked_object"
    "label=field_leave_play:actor:guide"
    "label=field_leave_play:object:bell"
    "label=field_handover_refused:shrine:blocked_actor"
    "label=field_handover_refused:shrine:blocked_boundary"
    "label=field_handover:camp->shrine@1,1"
    "label=wait:2"
    "label=wait:1"
    "label=field-runtime"
)
  require_text("${first}" "${needle}")
endforeach()

set(edit_root "${CMAKE_CURRENT_BINARY_DIR}/ct_m6_edited_campaign")
file(REMOVE_RECURSE "${edit_root}")
file(MAKE_DIRECTORY "${edit_root}")
file(COPY "${CT_CAMPAIGN_ROOT}/" DESTINATION "${edit_root}")
file(READ "${edit_root}/scripts/guide_talk.luau" guide_text)
string(REPLACE "keys = keys + 1" "keys = keys + 2" guide_text "${guide_text}")
file(WRITE "${edit_root}/scripts/guide_talk.luau" "${guide_text}")
run_campaign(edited "${edit_root}")
require_text("${edited}" "campaign_state counter=field.slice:campaign.counter/keys value=2")
string(FIND "${edited}" "campaign_state counter=field.slice:campaign.counter/keys value=1" unchanged_position)
if(NOT unchanged_position EQUAL -1)
  message(FATAL_ERROR "M6 edited script did not change observable field campaign state")
endif()
file(REMOVE_RECURSE "${edit_root}")

message(STATUS "M6 field headless reproducibility check passed")
