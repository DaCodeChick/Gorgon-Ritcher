if(NOT DEFINED GORGON_SOURCE_DIR)
  message(FATAL_ERROR "GORGON_SOURCE_DIR must be set")
endif()

set(failures "")

file(GLOB_RECURSE engine_files
  "${GORGON_SOURCE_DIR}/engine/*.hpp"
  "${GORGON_SOURCE_DIR}/engine/*.h"
  "${GORGON_SOURCE_DIR}/engine/*.cpp"
)
file(GLOB_RECURSE platform_files
  "${GORGON_SOURCE_DIR}/platform/*.hpp"
  "${GORGON_SOURCE_DIR}/platform/*.h"
  "${GORGON_SOURCE_DIR}/platform/*.cpp"
)
file(GLOB_RECURSE app_files
  "${GORGON_SOURCE_DIR}/app/*.hpp"
  "${GORGON_SOURCE_DIR}/app/*.h"
  "${GORGON_SOURCE_DIR}/app/*.cpp"
)
file(GLOB_RECURSE simulation_files
  "${GORGON_SOURCE_DIR}/simulation/*.hpp"
  "${GORGON_SOURCE_DIR}/simulation/*.h"
  "${GORGON_SOURCE_DIR}/simulation/*.cpp"
)
file(GLOB_RECURSE headless_files
  "${GORGON_SOURCE_DIR}/tools/*.hpp"
  "${GORGON_SOURCE_DIR}/tools/*.h"
  "${GORGON_SOURCE_DIR}/tools/*.cpp"
)
file(GLOB_RECURSE test_files
  "${GORGON_SOURCE_DIR}/tests/*.hpp"
  "${GORGON_SOURCE_DIR}/tests/*.h"
  "${GORGON_SOURCE_DIR}/tests/*.cpp"
)
set(first_party_cpp_files ${engine_files} ${platform_files} ${app_files}
    ${simulation_files} ${headless_files} ${test_files})
set(forbidden_tokens "nativeshvc|libretro|snes|wram|vram|oam|spc700|chrono|emulator|editor|steamworks|steam_api|itchio|gog")

foreach(file IN LISTS first_party_cpp_files)
  file(RELATIVE_PATH relative "${GORGON_SOURCE_DIR}" "${file}")
  file(READ "${file}" content)
  string(TOLOWER "${content}" lowered)

  if(lowered MATCHES "${forbidden_tokens}")
    string(APPEND failures "${relative}: contains a forbidden non-goal token\n")
  endif()

  if(relative MATCHES "^engine/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: core must not include platform or third-party headers\n")
  endif()
  if(relative MATCHES "^platform/" AND lowered MATCHES "#include.*(entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: platform boundary must not include EnTT or Luau\n")
  endif()
  if(relative MATCHES "^app/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: application must use platform interface, not dependency headers\n")
  endif()
  if(relative MATCHES "^simulation/" AND lowered MATCHES "#include.*(sdl3/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: simulation must not include SDL3 or Luau headers\n")
  endif()
  if(relative MATCHES "^simulation/include/" AND lowered MATCHES "#include.*entt/")
    string(APPEND failures "${relative}: public simulation headers must keep EnTT private\n")
  endif()
  if(relative MATCHES "^tools/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: headless tools must not include platform or dependency headers\n")
  endif()

  if(lowered MATCHES "namespace[ ]+gorgon|gorgon::")
    string(APPEND failures "${relative}: uses the retired C++ namespace; use ct\n")
  endif()
endforeach()

file(GLOB build_files "${GORGON_SOURCE_DIR}/cmake/*.cmake")
list(APPEND build_files
  "${GORGON_SOURCE_DIR}/CMakeLists.txt"
  "${GORGON_SOURCE_DIR}/CMakePresets.json"
)
foreach(file IN LISTS build_files)
  file(RELATIVE_PATH relative "${GORGON_SOURCE_DIR}" "${file}")
  file(READ "${file}" content)
  string(TOLOWER "${content}" lowered)
  if(lowered MATCHES "${forbidden_tokens}")
    string(APPEND failures "${relative}: contains a forbidden non-goal token\n")
  endif()
endforeach()

if(NOT failures STREQUAL "")
  message(FATAL_ERROR "M1/M2 boundary checks failed:\n${failures}")
endif()

message(STATUS "M1/M2 boundary checks passed: core/platform/simulation/headless boundaries, dependency allowlist, namespace and non-goal scan clean")
