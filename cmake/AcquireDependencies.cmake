cmake_minimum_required(VERSION 3.28)

# Project-managed acquisition of pinned third-party source archives.
# Run from the repository root:
#   cmake -P cmake/AcquireDependencies.cmake
# Sources and archives are stored under the git-ignored .deps/ directory.
# Configuration and building use only .deps/src/ and require no network access.

include("${CMAKE_CURRENT_LIST_DIR}/Dependencies.lock.cmake")

get_filename_component(CT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(CT_DEPS_DIR "${CT_ROOT}/.deps" CACHE PATH "Local project-managed dependency cache")
set(CT_ARCHIVES_DIR "${CT_DEPS_DIR}/archives")
set(CT_SOURCES_DIR "${CT_DEPS_DIR}/src")

file(MAKE_DIRECTORY "${CT_ARCHIVES_DIR}" "${CT_SOURCES_DIR}")

function(ct_acquire_dependency name version url sha256)
  set(archive_path "${CT_ARCHIVES_DIR}/${name}-${version}.tar.gz")
  if(NOT EXISTS "${archive_path}")
    message(STATUS "Downloading ${name} ${version}...")
    file(DOWNLOAD "${url}" "${archive_path}" SHOW_PROGRESS TLS_VERIFY ON STATUS download_status)
    list(GET download_status 0 status_code)
    if(NOT status_code EQUAL 0)
      list(GET download_status 1 status_message)
      file(REMOVE "${archive_path}")
      message(FATAL_ERROR "Download failed for ${name} ${version}: ${status_message}")
    endif()
  endif()

  file(SHA256 "${archive_path}" actual_sha256)
  if(NOT actual_sha256 STREQUAL sha256)
    file(REMOVE "${archive_path}")
    message(FATAL_ERROR
      "SHA256 mismatch for ${name} ${version}: expected ${sha256}, got ${actual_sha256}")
  endif()

  set(destination "${CT_SOURCES_DIR}/${name}")
  if(EXISTS "${destination}/CMakeLists.txt")
    message(STATUS "${name} ${version} already acquired at ${destination}")
    return()
  endif()

  set(staging "${CT_DEPS_DIR}/staging/${name}")
  file(REMOVE_RECURSE "${staging}")
  file(MAKE_DIRECTORY "${staging}")
  file(ARCHIVE_EXTRACT INPUT "${archive_path}" DESTINATION "${staging}")
  file(GLOB extracted_entries "${staging}/*")
  list(LENGTH extracted_entries entry_count)
  if(NOT entry_count EQUAL 1)
    message(FATAL_ERROR
      "Expected one top-level directory in ${archive_path}; found ${entry_count}")
  endif()
  list(GET extracted_entries 0 extracted_root)
  if(NOT IS_DIRECTORY "${extracted_root}")
    message(FATAL_ERROR "Expected extracted directory at ${extracted_root}")
  endif()

  file(REMOVE_RECURSE "${destination}")
  file(RENAME "${extracted_root}" "${destination}")
  file(REMOVE_RECURSE "${staging}")
  message(STATUS "Acquired ${name} ${version} at ${destination}")
endfunction()

ct_acquire_dependency(sdl3 "${CT_SDL3_VERSION}" "${CT_SDL3_URL}" "${CT_SDL3_SHA256}")
ct_acquire_dependency(entt "${CT_ENTT_VERSION}" "${CT_ENTT_URL}" "${CT_ENTT_SHA256}")
ct_acquire_dependency(luau "${CT_LUAU_VERSION}" "${CT_LUAU_URL}" "${CT_LUAU_SHA256}")

message(STATUS "All pinned dependencies are present under ${CT_DEPS_DIR}")
