if(NOT DEFINED CT_M3_DEMO)
  message(FATAL_ERROR "CT_M3_DEMO must be set")
endif()

execute_process(
  COMMAND "${CT_M3_DEMO}"
  RESULT_VARIABLE first_result
  OUTPUT_VARIABLE first_output
  ERROR_VARIABLE first_error
)
execute_process(
  COMMAND "${CT_M3_DEMO}"
  RESULT_VARIABLE second_result
  OUTPUT_VARIABLE second_output
  ERROR_VARIABLE second_error
)

if(NOT first_result EQUAL 0)
  message(FATAL_ERROR "M3 content demo failed on first run (${first_result}): ${first_error}")
endif()
if(NOT second_result EQUAL 0)
  message(FATAL_ERROR "M3 content demo failed on second run (${second_result}): ${second_error}")
endif()
if(NOT first_output STREQUAL second_output)
  message(FATAL_ERROR "M3 content demo output is not reproducible across runs")
endif()
if(NOT first_error STREQUAL "" OR NOT second_error STREQUAL "")
  message(FATAL_ERROR "M3 content demo wrote unexpected standard error output")
endif()

foreach(needle
    "m3-content-demo: resolved"
    "revision=ct-content-v1-"
    "semantic_fingerprint="
    "provenance_fingerprint="
    "contributor=core_team"
    "contributor=mod_team"
    "contributor=art_team"
    "refused_identity=content.invalid_namespace"
    "refused_conflict=content.composition_conflict"
    "preserved_revision="
    "refused_reference=content.reference_unresolved"
    "m3-content-demo: complete")
  string(FIND "${first_output}" "${needle}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "M3 content demo output is missing '${needle}'")
  endif()
endforeach()

message(STATUS "M3 content demo reproducibility check passed")
