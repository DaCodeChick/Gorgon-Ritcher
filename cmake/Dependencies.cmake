include("${CMAKE_CURRENT_LIST_DIR}/Dependencies.lock.cmake")

# Dependency sources live under the git-ignored project-managed cache.
# Acquisition is a separate explicit step: cmake -P cmake/AcquireDependencies.cmake
set(GORGON_DEPS_DIR "${CMAKE_SOURCE_DIR}/.deps" CACHE PATH "Local pinned dependency source cache")

foreach(dependency IN ITEMS sdl3 entt luau)
  if(NOT EXISTS "${GORGON_DEPS_DIR}/src/${dependency}/CMakeLists.txt")
    message(FATAL_ERROR
      "Missing pinned dependency source at ${GORGON_DEPS_DIR}/src/${dependency}. "
      "Run: cmake -P cmake/AcquireDependencies.cmake")
  endif()
endforeach()

message(STATUS "Using pinned dependencies: SDL3 ${GORGON_SDL3_VERSION}, EnTT ${GORGON_ENTT_VERSION}, Luau ${GORGON_LUAU_VERSION}")

set(SDL_SHARED OFF CACHE BOOL "Build SDL3 shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL3 static library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build SDL3 test library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Build SDL3 tests" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "Enable SDL3 installation" FORCE)
set(SDL_INSTALL_CPACK OFF CACHE BOOL "Enable SDL3 CPack installation" FORCE)
set(SDL_UNINSTALL OFF CACHE BOOL "Enable SDL3 uninstall target" FORCE)

add_subdirectory("${GORGON_DEPS_DIR}/src/sdl3" "${CMAKE_BINARY_DIR}/third_party/sdl3"
  EXCLUDE_FROM_ALL SYSTEM)

set(ENTT_INSTALL OFF CACHE BOOL "Enable EnTT installation" FORCE)
set(ENTT_BUILD_TESTING OFF CACHE BOOL "Build EnTT tests" FORCE)
set(ENTT_BUILD_TESTBED OFF CACHE BOOL "Build EnTT testbed" FORCE)
set(ENTT_BUILD_DOCS OFF CACHE BOOL "Build EnTT documentation" FORCE)

add_subdirectory("${GORGON_DEPS_DIR}/src/entt" "${CMAKE_BINARY_DIR}/third_party/entt"
  EXCLUDE_FROM_ALL SYSTEM)

set(LUAU_BUILD_CLI OFF CACHE BOOL "Build Luau command line tools" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "Build Luau tests" FORCE)
set(LUAU_BUILD_WEB OFF CACHE BOOL "Build Luau web module" FORCE)
set(LUAU_WERROR OFF CACHE BOOL "Treat Luau warnings as errors" FORCE)
set(LUAU_BUILD_SHARED OFF CACHE BOOL "Build Luau shared libraries" FORCE)
set(LUAU_EXTERN_C OFF CACHE BOOL "Use extern C for Luau APIs" FORCE)

add_subdirectory("${GORGON_DEPS_DIR}/src/luau" "${CMAKE_BINARY_DIR}/third_party/luau"
  EXCLUDE_FROM_ALL SYSTEM)
