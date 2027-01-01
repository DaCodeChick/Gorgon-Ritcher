# Explicit clang-format targets for first-party C++ source and headers.
# clang-format is discovered from the system or an explicitly supplied executable
# (CT_CLANG_FORMAT). It is never downloaded or installed, and ordinary engine builds
# do not require it.

set(CT_CLANG_FORMAT "" CACHE FILEPATH
  "Optional explicit clang-format executable path (system discovery is used when empty)")

set(_ct_clang_format "${CT_CLANG_FORMAT}")
if(_ct_clang_format STREQUAL "")
  find_program(_ct_clang_format_system
    NAMES clang-format clang-format-20 clang-format-19 clang-format-18 clang-format-17)
  if(_ct_clang_format_system)
    set(_ct_clang_format "${_ct_clang_format_system}")
  endif()
endif()

if(_ct_clang_format)
  message(STATUS "clang-format formatting targets enabled (${_ct_clang_format})")
else()
  message(STATUS "clang-format not found; ct_format/ct_format_check report the missing tool when invoked")
endif()

add_custom_target(ct_format
  COMMAND "${CMAKE_COMMAND}"
    "-DCT_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DCT_CLANG_FORMAT=${_ct_clang_format}"
    -DCT_FORMAT_MODE=format
    -P "${CMAKE_CURRENT_LIST_DIR}/FormatFiles.cmake"
  COMMENT "Formatting first-party C++ sources with clang-format"
  VERBATIM)

add_custom_target(ct_format_check
  COMMAND "${CMAKE_COMMAND}"
    "-DCT_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DCT_CLANG_FORMAT=${_ct_clang_format}"
    -DCT_FORMAT_MODE=check
    -P "${CMAKE_CURRENT_LIST_DIR}/FormatFiles.cmake"
  COMMENT "Checking first-party C++ formatting (non-mutating)"
  VERBATIM)
