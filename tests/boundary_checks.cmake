if(NOT DEFINED CT_SOURCE_DIR)
  message(FATAL_ERROR "CT_SOURCE_DIR must be set")
endif()

set(failures "")

file(GLOB_RECURSE engine_files
  "${CT_SOURCE_DIR}/engine/*.hpp"
  "${CT_SOURCE_DIR}/engine/*.h"
  "${CT_SOURCE_DIR}/engine/*.cpp"
)
file(GLOB_RECURSE platform_files
  "${CT_SOURCE_DIR}/platform/*.hpp"
  "${CT_SOURCE_DIR}/platform/*.h"
  "${CT_SOURCE_DIR}/platform/*.cpp"
)
file(GLOB_RECURSE app_files
  "${CT_SOURCE_DIR}/app/*.hpp"
  "${CT_SOURCE_DIR}/app/*.h"
  "${CT_SOURCE_DIR}/app/*.cpp"
)
file(GLOB_RECURSE simulation_files
  "${CT_SOURCE_DIR}/simulation/*.hpp"
  "${CT_SOURCE_DIR}/simulation/*.h"
  "${CT_SOURCE_DIR}/simulation/*.cpp"
)
file(GLOB_RECURSE content_files
  "${CT_SOURCE_DIR}/content/*.hpp"
  "${CT_SOURCE_DIR}/content/*.h"
  "${CT_SOURCE_DIR}/content/*.cpp"
)
file(GLOB_RECURSE content_io_files
  "${CT_SOURCE_DIR}/content_io/*.hpp"
  "${CT_SOURCE_DIR}/content_io/*.h"
  "${CT_SOURCE_DIR}/content_io/*.cpp"
)
file(GLOB_RECURSE campaign_files
  "${CT_SOURCE_DIR}/campaign/*.hpp"
  "${CT_SOURCE_DIR}/campaign/*.h"
  "${CT_SOURCE_DIR}/campaign/*.cpp"
)
file(GLOB_RECURSE scripting_files
  "${CT_SOURCE_DIR}/scripting/*.hpp"
  "${CT_SOURCE_DIR}/scripting/*.h"
  "${CT_SOURCE_DIR}/scripting/*.cpp"
)
file(GLOB_RECURSE headless_files
  "${CT_SOURCE_DIR}/tools/*.hpp"
  "${CT_SOURCE_DIR}/tools/*.h"
  "${CT_SOURCE_DIR}/tools/*.cpp"
)
file(GLOB_RECURSE test_files
  "${CT_SOURCE_DIR}/tests/*.hpp"
  "${CT_SOURCE_DIR}/tests/*.h"
  "${CT_SOURCE_DIR}/tests/*.cpp"
)
set(first_party_cpp_files ${engine_files} ${platform_files} ${app_files}
    ${content_files} ${content_io_files} ${campaign_files} ${scripting_files} ${simulation_files} ${headless_files} ${test_files})
set(forbidden_tokens "nativeshvc|libretro|snes|wram|vram|oam|spc700|chrono|emulator|editor|steamworks|steam_api|itchio|gog")
set(retired_naming "namespace[ ]+gorgon|gorgon::|#include[ ]*[<\"]gorgon/|gorgon_core|gorgon_platform_sdl|gorgon_sim|gorgon_headless|gorgon_m1_|gorgon_m2_|gorgon_configure_first_party_target|gorgon_acquire_dependency|gorgon_assert|gorgon_enable_sanitizers|gorgon_warnings_as_errors|gorgon_deps_dir|gorgon_source_dir|gorgon_[a-z0-9_]+")

foreach(file IN LISTS first_party_cpp_files)
  file(RELATIVE_PATH relative "${CT_SOURCE_DIR}" "${file}")
  file(READ "${file}" content)
  string(TOLOWER "${content}" lowered)
  string(TOLOWER "${relative}" relative_lowered)

  # The approved C++ standard-library <chrono>/std::chrono facilities are
  # permitted (for example in bounded performance checks); other uses of the
  # historical "chrono" token remain forbidden.
  string(REGEX REPLACE "std::chrono|<chrono>|#include[ ]*<chrono>" "" lowered_forbidden_scan "${lowered}")
  if(lowered_forbidden_scan MATCHES "${forbidden_tokens}")
    string(APPEND failures "${relative}: contains a forbidden non-goal token\n")
  endif()

  if(lowered MATCHES "${retired_naming}")
    string(APPEND failures "${relative}: uses a retired first-party naming convention; use ct/CT naming\n")
  endif()

  if(relative_lowered MATCHES "engine/include/gorgon|platform/include/gorgon|simulation/include/gorgon|content/include/gorgon|content_io/include/gorgon|campaign/include/gorgon")
    string(APPEND failures "${relative}: header directory still uses the retired gorgon namespace\n")
  endif()

  if(relative MATCHES "^content/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>)")
    string(APPEND failures "${relative}: content foundation must not include platform, third-party or filesystem headers\n")
  endif()
  if(relative MATCHES "^content_io/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|ct/campaign/)")
    string(APPEND failures "${relative}: content ingestion must not include platform, third-party or campaign headers\n")
  endif()
  if(relative MATCHES "^campaign/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content_io/|ct/content/(package|composition|resolver)\\.hpp)")
    string(APPEND failures "${relative}: campaign module must not include platform, third-party, filesystem or content construction headers\n")
  endif()
  if(relative MATCHES "^scripting/include/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>)")
    string(APPEND failures "${relative}: public scripting headers must not expose dependency or filesystem headers\n")
  endif()
  if(relative MATCHES "^scripting/" AND lowered MATCHES "#include.*(sdl3/|entt/|<filesystem>)")
    string(APPEND failures "${relative}: scripting module must not include SDL3, EnTT or filesystem headers\n")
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
  if(relative MATCHES "^simulation/" AND lowered MATCHES "#include.*(sdl3/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content/(package|composition|resolver)\\.hpp)")
    string(APPEND failures "${relative}: simulation must not include SDL3, Luau, filesystem or content construction/resolution headers\n")
  endif()
  if(relative MATCHES "^simulation/include/" AND lowered MATCHES "#include.*entt/")
    string(APPEND failures "${relative}: public simulation headers must keep EnTT private\n")
  endif()
  if(relative MATCHES "^tools/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: headless tools must not include platform or dependency headers\n")
  endif()
endforeach()

file(GLOB campaign_content_files
  "${CT_SOURCE_DIR}/campaigns/*/*.ctpkg"
  "${CT_SOURCE_DIR}/campaigns/*/*.luau"
)
foreach(file IN LISTS campaign_content_files)
  file(RELATIVE_PATH relative "${CT_SOURCE_DIR}" "${file}")
  file(READ "${file}" content)
  string(TOLOWER "${content}" lowered)
  if(lowered MATCHES "${forbidden_tokens}")
    string(APPEND failures "${relative}: contains a forbidden non-goal token\n")
  endif()
endforeach()

file(GLOB build_files "${CT_SOURCE_DIR}/cmake/*.cmake")
list(APPEND build_files
  "${CT_SOURCE_DIR}/CMakeLists.txt"
  "${CT_SOURCE_DIR}/CMakePresets.json"
  "${CT_SOURCE_DIR}/tests/headless_runner_check.cmake"
  "${CT_SOURCE_DIR}/tests/m3_demo_check.cmake"
  "${CT_SOURCE_DIR}/tests/m4_campaign_check.cmake"
  "${CT_SOURCE_DIR}/tests/m5_demo_check.cmake"
)
foreach(file IN LISTS build_files)
  file(RELATIVE_PATH relative "${CT_SOURCE_DIR}" "${file}")
  file(READ "${file}" content)
  string(TOLOWER "${content}" lowered)
  if(lowered MATCHES "${forbidden_tokens}")
    string(APPEND failures "${relative}: contains a forbidden non-goal token\n")
  endif()
  if(lowered MATCHES "${retired_naming}|add_executable\\(gorgon |target 'gorgon'|/bin/gorgon([^a-z0-9_-]|$)")
    string(APPEND failures "${relative}: uses a retired first-party naming convention; use ct/CT naming and gorgon-ritcher executables\n")
  endif()
endforeach()

if(NOT failures STREQUAL "")
  message(FATAL_ERROR "M1/M2/M3 boundary checks failed:\n${failures}")
endif()

message(STATUS "M1/M2/M3 boundary checks passed: core/platform/content/simulation/headless boundaries, dependency allowlist, ct naming and non-goal scan clean")
