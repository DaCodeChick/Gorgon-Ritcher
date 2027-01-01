# Optional Doxygen HTML documentation target (ct_docs).
# Doxygen is discovered through normal CMake/system tooling and is never downloaded,
# installed or required for ordinary engine compilation. Generated HTML is written to
# build/doxygen/html, which is git-ignored.

find_package(Doxygen QUIET)

if(DOXYGEN_EXECUTABLE)
  add_custom_target(ct_docs
    COMMAND "${DOXYGEN_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/Doxyfile"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Generating first-party Doxygen HTML documentation in build/doxygen/html"
    VERBATIM)
  message(STATUS "Doxygen documentation target ct_docs enabled (${DOXYGEN_EXECUTABLE})")
else()
  add_custom_target(ct_docs
    COMMAND "${CMAKE_COMMAND}" -E echo
            "ct_docs requires Doxygen; install doxygen or configure with -DDOXYGEN_EXECUTABLE=<path>"
    COMMAND "${CMAKE_COMMAND}" -E false
    VERBATIM)
  message(STATUS "Doxygen not found; optional target ct_docs reports the missing tool when invoked")
endif()
