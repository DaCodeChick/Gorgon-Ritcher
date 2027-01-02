# Explicit non-mutating naming verification targets for first-party C++.
# Python 3 is discovered from the system or supplied with CT_PYTHON_EXECUTABLE.
# It is never downloaded or installed, and ordinary builds do not require it.

set(CT_PYTHON_EXECUTABLE "" CACHE FILEPATH
  "Optional explicit Python 3 interpreter path for ct_naming_check (system discovery is used when empty)")

set(_ct_naming_python "${CT_PYTHON_EXECUTABLE}")
if(_ct_naming_python STREQUAL "")
  find_program(_ct_naming_python_system NAMES python3 python)
  if(_ct_naming_python_system)
    set(_ct_naming_python "${_ct_naming_python_system}")
  endif()
endif()

if(_ct_naming_python AND NOT _ct_naming_python MATCHES "NOTFOUND$")
  message(STATUS "naming verification targets enabled (${_ct_naming_python})")
else()
  set(_ct_naming_python "")
  message(STATUS "Python 3 not found; ct_naming_check reports the missing tool when invoked")
endif()

add_custom_target(ct_naming_check
  COMMAND "${CMAKE_COMMAND}"
    "-DCT_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DCT_PYTHON_EXECUTABLE=${_ct_naming_python}"
    -DCT_NAMING_MODE=check
    -P "${CMAKE_CURRENT_LIST_DIR}/NamingCheck.cmake"
  COMMENT "Checking first-party C++ identifier naming conventions (non-mutating)"
  VERBATIM)

add_custom_target(ct_naming_verifier_tests
  COMMAND "${CMAKE_COMMAND}"
    "-DCT_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DCT_PYTHON_EXECUTABLE=${_ct_naming_python}"
    -DCT_NAMING_MODE=tests
    -P "${CMAKE_CURRENT_LIST_DIR}/NamingCheck.cmake"
  COMMENT "Running focused naming-verifier regression tests"
  VERBATIM)
