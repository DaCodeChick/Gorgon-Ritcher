if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()
if(NOT DEFINED CT_CAMPAIGN_ROOT)
  message(FATAL_ERROR "CT_CAMPAIGN_ROOT must name the authored campaign directory")
endif()

function(run_campaign out_var)
  execute_process(
    COMMAND "${CT_HEADLESS}" --campaign-root "${CT_CAMPAIGN_ROOT}" ${ARGN}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
  )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "gorgon-ritcher-headless campaign run failed (${result}): ${error}")
  endif()
  if(NOT error STREQUAL "")
    message(FATAL_ERROR "gorgon-ritcher-headless campaign run wrote unexpected standard error: ${error}")
  endif()
  set(${out_var} "${output}" PARENT_SCOPE)
endfunction()

set(base_id "aurora.expedition:campaign.definition/aurora_expedition")
set(storm_id "aurora.stormwatch:campaign.definition/storm_watch")
set(base_inputs
  --campaign-id "${base_id}" --seed 42
  --input scout_tide --input gather --input prepare --input climb --input raise_beacon
)
set(storm_inputs
  --campaign-id "${storm_id}" --seed 43
  --input scout_tide --input gather --input prepare --input climb --input shelter
)

run_campaign(first "${base_inputs}" --dump-trace)
run_campaign(second "${base_inputs}" --dump-trace)
if(NOT first STREQUAL second)
  message(FATAL_ERROR "authored base campaign output differs between identical runs")
endif()

run_campaign(storm_first "${storm_inputs}")
run_campaign(storm_second "${storm_inputs}")
if(NOT storm_first STREQUAL storm_second)
  message(FATAL_ERROR "authored variant campaign output differs between identical runs")
endif()

foreach(needle
    "step=1 tick=0 input=scout_tide result=accepted"
    "step=5 tick=4 input=raise_beacon result=accepted"
    "lifecycle=completed"
    "outcome=aurora.expedition:campaign.outcome/dawn_discovery"
    "outcome_success=true"
    "transitions=5"
    "entities=5"
    "campaign_fingerprint="
    "simulation_fingerprint="
    "trace_fingerprint="
    "campaign_decision:aurora.expedition:campaign.stage/fork:climb:aurora.expedition:campaign.stage/summit_ridge"
    "campaign_outcome:aurora.expedition:campaign.outcome/dawn_discovery:success")
  string(FIND "${first}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "base campaign output is missing '${needle}'")
  endif()
endforeach()

foreach(needle
    "result=refused code=campaign.condition_unmet"
    "input=shelter result=accepted"
    "outcome=aurora.stormwatch:campaign.outcome/storm_shelter"
    "outcome_success=true"
    "accepted_inputs=4"
    "refused_inputs=1")
  string(FIND "${storm_first}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "variant campaign output is missing '${needle}'")
  endif()
endforeach()

run_campaign(base_refusal --campaign-id "${base_id}" --seed 7
  --input gather --input prepare --input ford)
foreach(needle
    "input=ford result=refused code=campaign.condition_unmet"
    "outcome=none"
    "outcome_success=none"
    "accepted_inputs=2"
    "refused_inputs=1")
  string(FIND "${base_refusal}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "base refusal output is missing '${needle}'")
  endif()
endforeach()

run_campaign(base_river --campaign-id "${base_id}" --seed 11
  --input scout_tide --input gather --input prepare --input ford --input follow_stream)
foreach(needle
    "outcome=aurora.expedition:campaign.outcome/river_passage"
    "outcome_success=true")
  string(FIND "${base_river}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "base river output is missing '${needle}'")
  endif()
endforeach()

run_campaign(variant_river --campaign-id "${storm_id}" --seed 11
  --input scout_tide --input gather --input prepare --input ford --input follow_stream)
foreach(needle
    "outcome=aurora.expedition:campaign.outcome/river_passage"
    "outcome_success=false")
  string(FIND "${variant_river}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "variant river output is missing '${needle}'")
  endif()
endforeach()

execute_process(
  COMMAND "${CT_HEADLESS}" --campaign-root "${CT_CAMPAIGN_ROOT}" --campaign-id "${base_id}" --ticks 1
  RESULT_VARIABLE incompatible_result
  ERROR_VARIABLE incompatible_error
)
if(incompatible_result EQUAL 0)
  message(FATAL_ERROR "headless accepted --ticks with campaign options")
endif()

message(STATUS "M4 authored campaign headless reproducibility check passed")
