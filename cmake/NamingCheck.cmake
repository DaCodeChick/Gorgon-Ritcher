# Implementation script for ct_naming_check and ct_naming_verifier_tests.
# Scope is the first-party include/, src/, tools/ and tests/ C++ sources/headers.
# The verifier is non-mutating and excludes third-party sources, .deps/ and build
# outputs.

if(NOT DEFINED CT_SOURCE_DIR OR NOT DEFINED CT_NAMING_MODE)
  message(FATAL_ERROR "CT_SOURCE_DIR and CT_NAMING_MODE must be set")
endif()

if(NOT CT_NAMING_MODE STREQUAL "check" AND NOT CT_NAMING_MODE STREQUAL "tests")
  message(FATAL_ERROR "Invalid CT_NAMING_MODE='${CT_NAMING_MODE}'; expected 'check' or 'tests'")
endif()

if(NOT DEFINED CT_PYTHON_EXECUTABLE OR "${CT_PYTHON_EXECUTABLE}" STREQUAL ""
   OR "${CT_PYTHON_EXECUTABLE}" MATCHES "NOTFOUND$")
  message(FATAL_ERROR
    "Python 3 is required for ct_naming_check/ct_naming_verifier_tests but was not found. "
    "Install Python 3 or configure with -DCT_PYTHON_EXECUTABLE=/path/to/python3.")
endif()
if(NOT EXISTS "${CT_PYTHON_EXECUTABLE}" OR IS_DIRECTORY "${CT_PYTHON_EXECUTABLE}")
  message(FATAL_ERROR
    "Configured Python interpreter '${CT_PYTHON_EXECUTABLE}' does not exist or is not an executable file. "
    "Set -DCT_PYTHON_EXECUTABLE=/path/to/python3.")
endif()

if(CT_NAMING_MODE STREQUAL "tests")
  execute_process(
    COMMAND "${CT_PYTHON_EXECUTABLE}" "${CT_SOURCE_DIR}/verification/naming/test_check_naming.py"
    WORKING_DIRECTORY "${CT_SOURCE_DIR}"
    RESULT_VARIABLE ct_naming_result
    OUTPUT_VARIABLE ct_naming_output
    ERROR_VARIABLE ct_naming_error
  )
else()
  execute_process(
    COMMAND "${CT_PYTHON_EXECUTABLE}" "${CT_SOURCE_DIR}/verification/naming/check_naming.py"
      --root "${CT_SOURCE_DIR}"
      --exceptions "${CT_SOURCE_DIR}/verification/naming/naming_exceptions.json"
    WORKING_DIRECTORY "${CT_SOURCE_DIR}"
    RESULT_VARIABLE ct_naming_result
    OUTPUT_VARIABLE ct_naming_output
    ERROR_VARIABLE ct_naming_error
  )
endif()

if(NOT ct_naming_result EQUAL 0)
  message(FATAL_ERROR
    "ct_naming_check failed with exit code ${ct_naming_result}:\n"
    "${ct_naming_output}${ct_naming_error}")
endif()

if(NOT ct_naming_output STREQUAL "")
  message(STATUS "${ct_naming_output}")
endif()
if(NOT ct_naming_error STREQUAL "")
  message(STATUS "${ct_naming_error}")
endif()
