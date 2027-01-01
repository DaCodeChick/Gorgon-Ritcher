if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()
if(NOT DEFINED CT_CT_ROOT)
  message(FATAL_ERROR "CT_CT_ROOT must name the CT-compatible battle slice directory")
endif()
if(NOT DEFINED CT_CIVIC_ROOT)
  message(FATAL_ERROR "CT_CIVIC_ROOT must name the civic battle slice directory")
endif()

function(run_battle out_var root campaign provider encounter script ticks)
  execute_process(COMMAND "${CT_HEADLESS}"
    --campaign-root "${root}" --campaign-id "${campaign}"
    --battle-provider "${provider}" --battle-encounter "${encounter}"
    --seed 7 --battle-ticks "${ticks}" --grant "${script}=rules.hook"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "M8 battle headless run failed (${result}): ${error}\n${output}")
  endif()
  if(NOT error STREQUAL "")
    message(FATAL_ERROR "M8 battle headless run wrote unexpected standard error: ${error}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

function(require_text text needle)
  string(FIND "${text}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M8 battle headless output is missing '${needle}':\n${text}")
  endif()
endfunction()

run_battle(ct_first "${CT_CT_ROOT}" "battle.ct:campaign.definition/skirmish"
  "battle.ct:battle.profile/ct_compat" "battle.ct:battle.encounter/skirmish"
  "battle.ct:script.definition/rules" 30)
run_battle(ct_second "${CT_CT_ROOT}" "battle.ct:campaign.definition/skirmish"
  "battle.ct:battle.profile/ct_compat" "battle.ct:battle.encounter/skirmish"
  "battle.ct:script.definition/rules" 30)
if(NOT ct_first STREQUAL ct_second)
  message(FATAL_ERROR "M8 CT-compatible headless output differs between identical runs")
endif()
string(SHA256 ct_digest "${ct_first}")
if(NOT ct_digest STREQUAL "a4dec23b958405a1eca92039a4208093f372a20de71c6e57f0c84b02ed8a45de")
  message(FATAL_ERROR "M8 CT-compatible reference output SHA-256 mismatch: ${ct_digest}")
endif()
foreach(needle
    "battle_provider id=battle.ct:battle.profile/ct_compat version=1 tag=ct_like encounter=battle.ct:battle.encounter/skirmish seed=7"
    "battle_result lifecycle=completed ticks=29 round=0 participants=4"
    "battle_outcome token=victory success=1 battle_token=bt-7-6735d8eba011dd77"
    "battle_reward token=xp counter=battle.ct:campaign.counter/xp amount=10"
    "battle_reward token=gold counter=battle.ct:campaign.counter/gold amount=5"
    "battle_consequence token=cleared flag=battle.ct:campaign.flag/cleared value=1"
    "battle_progression character=battle.ct:battle.character/hero experience=10"
    "battle_progression character=battle.ct:battle.character/healer experience=10"
    "battle_observation kind=battle.entry"
    "battle_observation kind=battle.ready"
    "battle_observation kind=battle.rng_draw"
    "battle_observation kind=battle.target_selected"
    "battle_observation kind=battle.resource_changed"
    "battle_observation kind=battle.defeated"
    "battle_observation kind=battle.completed")
  require_text("${ct_first}" "${needle}")
endforeach()

run_battle(civic_first "${CT_CIVIC_ROOT}" "battle.civic:campaign.definition/council"
  "battle.civic:battle.profile/civic_round" "battle.civic:battle.encounter/council"
  "battle.civic:script.definition/rules" 20)
run_battle(civic_second "${CT_CIVIC_ROOT}" "battle.civic:campaign.definition/council"
  "battle.civic:battle.profile/civic_round" "battle.civic:battle.encounter/council"
  "battle.civic:script.definition/rules" 20)
if(NOT civic_first STREQUAL civic_second)
  message(FATAL_ERROR "M8 civic headless output differs between identical runs")
endif()
string(SHA256 civic_digest "${civic_first}")
if(NOT civic_digest STREQUAL "f5b360b3a836c91f7ce76343b2b2bd8e6b766e6b691b20fbc6dd5a2013c8495f")
  message(FATAL_ERROR "M8 civic reference output SHA-256 mismatch: ${civic_digest}")
endif()
foreach(needle
    "battle_provider id=battle.civic:battle.profile/civic_round version=1 tag=civic_round encounter=battle.civic:battle.encounter/council seed=7"
    "battle_result lifecycle=completed ticks=5 round=2 participants=5"
    "battle_outcome token=passed success=1 battle_token=bt-7-fddbdedc417b258b"
    "battle_reward token=standing counter=battle.civic:campaign.counter/standing amount=63"
    "battle_consequence token=motion flag=battle.civic:campaign.flag/motion_passed value=1"
    "battle_progression character=battle.civic:battle.character/speaker experience=63"
    "battle_observation kind=battle.round")
  require_text("${civic_first}" "${needle}")
endforeach()

# Same executable, modified authored script: stronger strike changes gameplay output.
set(edit_root "${CMAKE_CURRENT_BINARY_DIR}/ct_m8_edited_ct_slice")
file(REMOVE_RECURSE "${edit_root}")
file(MAKE_DIRECTORY "${edit_root}")
file(COPY "${CT_CT_ROOT}/" DESTINATION "${edit_root}")
file(READ "${edit_root}/scripts/rules.luau" script_text)
string(REPLACE "input.roll - 2" "input.roll + 20" script_text "${script_text}")
file(WRITE "${edit_root}/scripts/rules.luau" "${script_text}")
run_battle(ct_edited "${edit_root}" "battle.ct:campaign.definition/skirmish"
  "battle.ct:battle.profile/ct_compat" "battle.ct:battle.encounter/skirmish"
  "battle.ct:script.definition/rules" 30)
string(SHA256 edited_digest "${ct_edited}")
if(edited_digest STREQUAL ct_digest)
  message(FATAL_ERROR "Authored script edit did not change M8 battle output")
endif()
require_text("${ct_edited}" "battle_result lifecycle=completed")
file(REMOVE_RECURSE "${edit_root}")

message(STATUS "M8 battle headless reproducibility check passed")
