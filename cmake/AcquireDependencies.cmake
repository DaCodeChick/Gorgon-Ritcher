cmake_minimum_required(VERSION 3.28)

# Explicit pinned dependency acquisition for Gorgon Ritcher.
# Run from the repository root:
#   cmake -P cmake/AcquireDependencies.cmake
# Sources, archives and verification stamps are stored under the git-ignored
# .deps/ directory. Configuration can then reuse verified cached sources or
# archives without network access.

include("${CMAKE_CURRENT_LIST_DIR}/Dependencies.lock.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/DependencyCache.cmake")

get_filename_component(CT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CT_DEPS_DIR "${CT_ROOT}/.deps" CACHE PATH "Local project-local dependency cache")
if(NOT DEFINED CT_ALLOW_DEPENDENCY_DOWNLOAD)
  set(CT_ALLOW_DEPENDENCY_DOWNLOAD ON)
endif()

file(MAKE_DIRECTORY "${CT_DEPS_DIR}/archives" "${CT_DEPS_DIR}/src" "${CT_DEPS_DIR}/verified")

foreach(dependency IN ITEMS sdl3 entt luau)
  string(TOUPPER "${dependency}" upper)
  ct_dependency_resolve_pinned(
    "${dependency}"
    "${CT_${upper}_VERSION}"
    "${CT_${upper}_URL}"
    "${CT_${upper}_SHA256}"
    "${CT_ALLOW_DEPENDENCY_DOWNLOAD}"
    ok method location reason
  )
  if(NOT ok)
    message(FATAL_ERROR "Failed to resolve pinned ${dependency} ${CT_${upper}_VERSION}: ${reason}")
  endif()
  if(method STREQUAL "pinned-acquisition")
    message(STATUS "Acquired pinned ${dependency} ${CT_${upper}_VERSION} via ${method} at ${location} (SHA256 verified)")
  elseif(method STREQUAL "cached-archive")
    message(STATUS "Extracted pinned ${dependency} ${CT_${upper}_VERSION} from verified cached archive via ${method} at ${location}")
  else()
    message(STATUS "Verified pinned ${dependency} ${CT_${upper}_VERSION} source stamp at ${location} (SHA256 verified archive)")
  endif()
endforeach()

message(STATUS "All pinned dependencies are present under ${CT_DEPS_DIR}")
