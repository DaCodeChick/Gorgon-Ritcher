# Implementation script for ct_format and ct_format_check.
# Formatting scope: first-party engine, platform, simulation, content, app, tools and
# tests C++ sources/headers only. Third-party sources, .deps/, build outputs, generated
# files, reference corpora, historical research evidence and non-C++ files are excluded.

if(NOT DEFINED CT_SOURCE_DIR OR NOT DEFINED CT_FORMAT_MODE)
  message(FATAL_ERROR "CT_SOURCE_DIR and CT_FORMAT_MODE must be set")
endif()

if(NOT CT_FORMAT_MODE STREQUAL "format" AND NOT CT_FORMAT_MODE STREQUAL "check")
  message(FATAL_ERROR "Invalid CT_FORMAT_MODE='${CT_FORMAT_MODE}'; expected 'format' or 'check'")
endif()

if(NOT DEFINED CT_CLANG_FORMAT OR "${CT_CLANG_FORMAT}" STREQUAL ""
   OR "${CT_CLANG_FORMAT}" MATCHES "NOTFOUND$")
  message(FATAL_ERROR
    "clang-format is required for ct_format/ct_format_check but was not found. "
    "Install clang-format (17 or newer; configuration uses RemoveBracesLLVM) or configure "
    "with -DCT_CLANG_FORMAT=/path/to/clang-format.")
endif()
if(NOT EXISTS "${CT_CLANG_FORMAT}" OR IS_DIRECTORY "${CT_CLANG_FORMAT}")
  message(FATAL_ERROR
    "Configured clang-format executable '${CT_CLANG_FORMAT}' does not exist or is not an "
    "executable file. Set -DCT_CLANG_FORMAT=/path/to/clang-format.")
endif()

set(ct_format_files "")
foreach(root IN ITEMS engine platform simulation content content_io scripting campaign app tools tests)
  if(IS_DIRECTORY "${CT_SOURCE_DIR}/${root}")
    foreach(extension IN ITEMS hpp h cpp cc cxx)
      file(GLOB_RECURSE matched
        "${CT_SOURCE_DIR}/${root}/*.${extension}")
      list(APPEND ct_format_files ${matched})
    endforeach()
  endif()
endforeach()
list(REMOVE_DUPLICATES ct_format_files)
list(SORT ct_format_files)

if(ct_format_files STREQUAL "")
  message(FATAL_ERROR "No first-party C++ source or header files were found under ${CT_SOURCE_DIR}")
endif()

list(LENGTH ct_format_files ct_format_file_count)

if(CT_FORMAT_MODE STREQUAL "format")
  execute_process(
    COMMAND "${CT_CLANG_FORMAT}" --style=file -i ${ct_format_files}
    RESULT_VARIABLE ct_clang_format_result
    OUTPUT_VARIABLE ct_clang_format_output
    ERROR_VARIABLE ct_clang_format_error
  )
  if(NOT ct_clang_format_result EQUAL 0)
    message(FATAL_ERROR
      "clang-format failed with exit code ${ct_clang_format_result}:\n"
      "${ct_clang_format_output}${ct_clang_format_error}")
  endif()
  message(STATUS "ct_format: formatted ${ct_format_file_count} first-party C++ files")
else()
  execute_process(
    COMMAND "${CT_CLANG_FORMAT}" --style=file --dry-run --Werror ${ct_format_files}
    RESULT_VARIABLE ct_clang_format_result
    OUTPUT_VARIABLE ct_clang_format_output
    ERROR_VARIABLE ct_clang_format_error
  )
  if(NOT ct_clang_format_result EQUAL 0)
    message(FATAL_ERROR
      "ct_format_check: first-party C++ formatting differs from .clang-format "
      "(${ct_format_file_count} files checked):\n"
      "${ct_clang_format_output}${ct_clang_format_error}")
  endif()
  message(STATUS "ct_format_check: ${ct_format_file_count} first-party C++ files conform to .clang-format")
endif()
