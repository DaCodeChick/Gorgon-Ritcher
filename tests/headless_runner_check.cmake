if(NOT DEFINED CT_HEADLESS)
  message(FATAL_ERROR "CT_HEADLESS must name the gorgon-ritcher-headless executable")
endif()

execute_process(
  COMMAND "${CT_HEADLESS}" --ticks 8 --seed 42 --dump-trace
  RESULT_VARIABLE run1_result
  OUTPUT_VARIABLE run1_output
  ERROR_VARIABLE run1_error
)
execute_process(
  COMMAND "${CT_HEADLESS}" --ticks 8 --seed 42 --dump-trace
  RESULT_VARIABLE run2_result
  OUTPUT_VARIABLE run2_output
  ERROR_VARIABLE run2_error
)

if(NOT run1_result EQUAL 0 OR NOT run2_result EQUAL 0)
  message(FATAL_ERROR "gorgon-ritcher-headless failed: ${run1_result}/${run1_error}; ${run2_result}/${run2_error}")
endif()
if(NOT run1_output STREQUAL run2_output)
  message(FATAL_ERROR "gorgon-ritcher-headless output differs between identical runs")
endif()
if(NOT run1_output MATCHES "gorgon-ritcher-headless: deterministic core")
  message(FATAL_ERROR "gorgon-ritcher-headless output is missing the deterministic core summary")
endif()
if(NOT run1_output MATCHES "state_fingerprint=[0-9A-F]+")
  message(FATAL_ERROR "gorgon-ritcher-headless output is missing state_fingerprint")
endif()
if(NOT run1_output MATCHES "trace_fingerprint=[0-9A-F]+")
  message(FATAL_ERROR "gorgon-ritcher-headless output is missing trace_fingerprint")
endif()
if(NOT run1_output MATCHES "trace_dropped=0")
  message(FATAL_ERROR "gorgon-ritcher-headless bounded trace unexpectedly dropped events")
endif()

message(STATUS "M2 headless runner reproducibility passed")
