if(NOT DEFINED CT_SOURCE_DIR)
  message(FATAL_ERROR "CT_SOURCE_DIR must be set")
endif()

set(failures "")

file(GLOB_RECURSE core_files
  "${CT_SOURCE_DIR}/src/core/*.hpp"
  "${CT_SOURCE_DIR}/src/core/*.h"
  "${CT_SOURCE_DIR}/src/core/*.cpp"
)
file(GLOB_RECURSE platform_files
  "${CT_SOURCE_DIR}/src/platform/*.hpp"
  "${CT_SOURCE_DIR}/src/platform/*.h"
  "${CT_SOURCE_DIR}/src/platform/*.cpp"
)
file(GLOB_RECURSE app_files
  "${CT_SOURCE_DIR}/src/app/*.hpp"
  "${CT_SOURCE_DIR}/src/app/*.h"
  "${CT_SOURCE_DIR}/src/app/*.cpp"
)
file(GLOB_RECURSE simulation_files
  "${CT_SOURCE_DIR}/src/simulation/*.hpp"
  "${CT_SOURCE_DIR}/src/simulation/*.h"
  "${CT_SOURCE_DIR}/src/simulation/*.cpp"
)
file(GLOB_RECURSE content_files
  "${CT_SOURCE_DIR}/src/content/*.hpp"
  "${CT_SOURCE_DIR}/src/content/*.h"
  "${CT_SOURCE_DIR}/src/content/*.cpp"
)
file(GLOB_RECURSE content_io_files
  "${CT_SOURCE_DIR}/src/content_io/*.hpp"
  "${CT_SOURCE_DIR}/src/content_io/*.h"
  "${CT_SOURCE_DIR}/src/content_io/*.cpp"
)
file(GLOB_RECURSE campaign_files
  "${CT_SOURCE_DIR}/src/campaign/*.hpp"
  "${CT_SOURCE_DIR}/src/campaign/*.h"
  "${CT_SOURCE_DIR}/src/campaign/*.cpp"
)
file(GLOB_RECURSE field_files
  "${CT_SOURCE_DIR}/src/field/*.hpp"
  "${CT_SOURCE_DIR}/src/field/*.h"
  "${CT_SOURCE_DIR}/src/field/*.cpp"
)
file(GLOB_RECURSE presentation_files
  "${CT_SOURCE_DIR}/src/presentation/*.hpp"
  "${CT_SOURCE_DIR}/src/presentation/*.h"
  "${CT_SOURCE_DIR}/src/presentation/*.cpp"
)
file(GLOB_RECURSE scripting_files
  "${CT_SOURCE_DIR}/src/scripting/*.hpp"
  "${CT_SOURCE_DIR}/src/scripting/*.h"
  "${CT_SOURCE_DIR}/src/scripting/*.cpp"
)
file(GLOB_RECURSE public_header_files
  "${CT_SOURCE_DIR}/include/ct/*/*.hpp"
  "${CT_SOURCE_DIR}/include/ct/*/*.h"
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
set(first_party_cpp_files ${core_files} ${platform_files} ${app_files}
    ${content_files} ${content_io_files} ${campaign_files} ${scripting_files}
    ${simulation_files} ${field_files} ${presentation_files} ${public_header_files} ${headless_files} ${test_files})
set(forbidden_tokens "nativeshvc|libretro|snes|wram|vram|oam|spc700|chrono|emulator|editor|steamworks|steam_api|itchio|gog")
set(retired_naming "namespace[ ]+gorgon|gorgon::|#include[ ]*[<\\\"]gorgon/|gorgon_core|gorgon_platform_sdl|gorgon_sim|gorgon_headless|gorgon_m1_|gorgon_m2_|gorgon_configure_first_party_target|gorgon_acquire_dependency|gorgon_assert|gorgon_enable_sanitizers|gorgon_warnings_as_errors|gorgon_deps_dir|gorgon_source_dir|gorgon_[a-z0-9_]+")
# First-party C++ namespace declarations and qualified names must use the
# migrated PascalCase namespaces. First-party detail/Detail sub-namespaces are
# prohibited. CMake namespaced targets use the CT:: root namespace; unnamespaced
# targets and filesystem paths retain their established conventions.
set(retired_cpp_namespace "namespace[ \t]+ct([^A-Za-z0-9_]|$)|namespace[ \t]+CT::[a-z_]+|(^|[^A-Za-z0-9_])ct::(core|platform|platform_sdl|app|content_model|content|content_io|sim|scripting|campaign|field|presentation|battle|headless)([^A-Za-z0-9_]|$)")
set(retired_detail_namespace "namespace[ \t]+(CT::)?[A-Za-z0-9_:]*[Dd]etail([^A-Za-z0-9_]|$)|(^|[^A-Za-z0-9_])(CT::)?[A-Za-z0-9_:]*::[Dd]etail(::|[^A-Za-z0-9_]|$)")

# First-party include-root access policy. The centralized include/ root makes every
# public header physically reachable; these per-module allowlists retain the logical
# dependency boundaries enforced by the CMake target graph.
set(core_include_areas "core")
set(platform_include_areas "core|platform")
set(content_include_areas "core|content")
set(content_io_include_areas "core|content|content_io")
set(simulation_include_areas "core|content|sim")
set(scripting_include_areas "core|content|sim|scripting")
set(battle_include_areas "core|content|sim|scripting|battle")
set(campaign_include_areas "core|content|sim|scripting|campaign|field|presentation|battle")
set(field_include_areas "core|content|sim|field")
set(presentation_include_areas "core|content|presentation")
set(persistence_include_areas "core|content|sim|scripting|campaign|field|presentation|battle|persistence")
set(app_include_areas "core|platform")
set(tool_include_areas "core|platform|content|content_io|sim|scripting|campaign|field|presentation|battle|persistence")
set(test_include_areas "core|platform|content|content_io|sim|scripting|campaign|field|presentation|battle|persistence")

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

  if(content MATCHES "${retired_cpp_namespace}")
    string(APPEND failures "${relative}: uses a retired lowercase first-party C++ namespace; use PascalCase CT namespaces\n")
  endif()

  if(content MATCHES "${retired_detail_namespace}")
    string(APPEND failures "${relative}: uses a prohibited first-party detail/Detail namespace; use the owning domain namespace or anonymous namespace\n")
  endif()

  if(relative_lowered MATCHES "^include/ct/gorgon/")
    string(APPEND failures "${relative}: header directory still uses the retired gorgon namespace\n")
  endif()

  set(allowed_include_areas "")
  if(relative MATCHES "^src/core/")
    set(allowed_include_areas "${core_include_areas}")
  elseif(relative MATCHES "^src/platform/")
    set(allowed_include_areas "${platform_include_areas}")
  elseif(relative MATCHES "^src/content/")
    set(allowed_include_areas "${content_include_areas}")
  elseif(relative MATCHES "^src/content_io/")
    set(allowed_include_areas "${content_io_include_areas}")
  elseif(relative MATCHES "^src/simulation/")
    set(allowed_include_areas "${simulation_include_areas}")
  elseif(relative MATCHES "^src/scripting/")
    set(allowed_include_areas "${scripting_include_areas}")
  elseif(relative MATCHES "^src/battle/")
    set(allowed_include_areas "${battle_include_areas}")
  elseif(relative MATCHES "^src/campaign/")
    set(allowed_include_areas "${campaign_include_areas}")
  elseif(relative MATCHES "^src/field/")
    set(allowed_include_areas "${field_include_areas}")
  elseif(relative MATCHES "^src/presentation/")
    set(allowed_include_areas "${presentation_include_areas}")
  elseif(relative MATCHES "^src/persistence/")
    set(allowed_include_areas "${persistence_include_areas}")
  elseif(relative MATCHES "^src/app/")
    set(allowed_include_areas "${app_include_areas}")
  elseif(relative MATCHES "^include/ct/core/")
    set(allowed_include_areas "${core_include_areas}")
  elseif(relative MATCHES "^include/ct/platform/")
    set(allowed_include_areas "${platform_include_areas}")
  elseif(relative MATCHES "^include/ct/content/")
    set(allowed_include_areas "${content_include_areas}")
  elseif(relative MATCHES "^include/ct/content_io/")
    set(allowed_include_areas "${content_io_include_areas}")
  elseif(relative MATCHES "^include/ct/sim/")
    set(allowed_include_areas "${simulation_include_areas}")
  elseif(relative MATCHES "^include/ct/scripting/")
    set(allowed_include_areas "${scripting_include_areas}")
  elseif(relative MATCHES "^include/ct/battle/")
    set(allowed_include_areas "${battle_include_areas}")
  elseif(relative MATCHES "^include/ct/campaign/")
    set(allowed_include_areas "${campaign_include_areas}")
  elseif(relative MATCHES "^include/ct/field/")
    set(allowed_include_areas "${field_include_areas}")
  elseif(relative MATCHES "^include/ct/presentation/")
    set(allowed_include_areas "${presentation_include_areas}")
  elseif(relative MATCHES "^include/ct/persistence/")
    set(allowed_include_areas "${persistence_include_areas}")
  elseif(relative MATCHES "^tools/")
    set(allowed_include_areas "${tool_include_areas}")
  elseif(relative MATCHES "^tests/")
    set(allowed_include_areas "${test_include_areas}")
  endif()

  if(allowed_include_areas STREQUAL "")
    string(APPEND failures "${relative}: is outside the recognized first-party module layout\n")
  else()
    string(REGEX MATCHALL "#include[ \t]*[<\"]ct/[a-z_]+/" ct_includes "${lowered}")
    foreach(ct_include IN LISTS ct_includes)
      string(REGEX REPLACE "^#include[ \t]*[<\"]ct/([a-z_]+)/$" "\\1" include_area "${ct_include}")
      if(NOT include_area MATCHES "^(${allowed_include_areas})$")
        string(APPEND failures
          "${relative}: unauthorized first-party include area 'ct/${include_area}/' under centralized include root\n")
      endif()
    endforeach()
  endif()

  if(relative MATCHES "^(src/content/|include/ct/content/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>)")
    string(APPEND failures "${relative}: content foundation must not include platform, third-party or filesystem headers\n")
  endif()
  if(relative MATCHES "^(src/content_io/|include/ct/content_io/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|ct/campaign/)")
    string(APPEND failures "${relative}: content ingestion must not include platform, third-party or campaign headers\n")
  endif()
  if(relative MATCHES "^(src/campaign/|include/ct/campaign/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content_io/|ct/content/(package|composition|resolver)\\.hpp)")
    string(APPEND failures "${relative}: campaign module must not include platform, third-party, filesystem or content construction headers\n")
  endif()
  if(relative MATCHES "^include/ct/scripting/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>)")
    string(APPEND failures "${relative}: public scripting headers must not expose dependency or filesystem headers\n")
  endif()
  if(relative MATCHES "^(src/scripting/|include/ct/scripting/)" AND lowered MATCHES "#include.*(sdl3/|entt/|<filesystem>)")
    string(APPEND failures "${relative}: scripting module must not include SDL3, EnTT or filesystem headers\n")
  endif()
  if(relative MATCHES "^(src/core/|include/ct/core/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: core must not include platform or third-party headers\n")
  endif()
  if(relative MATCHES "^(src/platform/|include/ct/platform/)" AND lowered MATCHES "#include.*(entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: platform boundary must not include EnTT or Luau\n")
  endif()
  if(relative MATCHES "^src/app/" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h)")
    string(APPEND failures "${relative}: application must use platform interface, not dependency headers\n")
  endif()
  if(relative MATCHES "^(src/simulation/|include/ct/sim/)" AND lowered MATCHES "#include.*(sdl3/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content/(package|composition|resolver)\\.hpp)")
    string(APPEND failures "${relative}: simulation must not include SDL3, Luau, filesystem or content construction/resolution headers\n")
  endif()
  if(relative MATCHES "^include/ct/sim/" AND lowered MATCHES "#include.*entt/")
    string(APPEND failures "${relative}: public simulation headers must keep EnTT private\n")
  endif()
  if(relative MATCHES "^(src/field/|include/ct/field/)" AND lowered MATCHES "#include.*(sdl3/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content_io/|ct/campaign/|ct/scripting/)")
    string(APPEND failures "${relative}: field module must not include platform, Luau, filesystem, content_io, campaign or scripting headers\n")
  endif()
  if(relative MATCHES "^include/ct/field/" AND lowered MATCHES "#include.*entt/")
    string(APPEND failures "${relative}: public field headers must keep EnTT private\n")
  endif()
  if(relative MATCHES "^(src/presentation/|include/ct/presentation/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|<filesystem>|ct/content_io/|ct/campaign/|ct/scripting/|ct/field/|ct/content/(package|composition|resolver)\\.hpp)")
    string(APPEND failures "${relative}: presentation module must not include platform, third-party, filesystem, content construction, campaign, scripting or field headers\n")
  endif()
  if(relative MATCHES "^(src/persistence/|include/ct/persistence/)" AND lowered MATCHES "#include.*(sdl3/|entt/|lua\\.h|lualib\\.h|luacode\\.h|ct/platform/|ct/content_io/)")
    string(APPEND failures "${relative}: persistence module must not include platform, third-party, content_io or platform-specific headers\n")
  endif()
  if(relative MATCHES "^tools/converter/" AND lowered MATCHES "#include.*ct/(battle|campaign|field|presentation|persistence|scripting|sim|platform|app)/")
    string(APPEND failures "${relative}: converter must not include runtime, presentation or crafting module headers\n")
  endif()
  if(relative MATCHES "^(src/|include/|tools/)" AND NOT relative MATCHES "^tools/(converter|m10_budget)/" AND lowered MATCHES "#include[ ]*[<\"](converter|conversion_types|converter_internal|ir|provenance|rom)\\.hpp[>\"]|tools/converter/")
    string(APPEND failures "${relative}: runtime and universal modules must not include converter implementation headers\n")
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
  "${CT_SOURCE_DIR}/tests/m6_demo_check.cmake"
  "${CT_SOURCE_DIR}/tests/m7_demo_check.cmake"
  "${CT_SOURCE_DIR}/tests/m9_demo_check.cmake"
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
  if(content MATCHES "(^|[^A-Za-z0-9_])ct:[:][a-z_][A-Za-z0-9_]*")
    string(APPEND failures "${relative}: uses a lowercase ct:: CMake target alias/reference; use PascalCase CT:: domain targets\n")
  endif()
endforeach()

if(NOT failures STREQUAL "")
  message(FATAL_ERROR "Architectural boundary checks failed:\n${failures}")
endif()

message(STATUS "Architectural boundary checks passed: centralized include-root access policy, core/platform/content/simulation/headless boundaries, dependency allowlist, CT C++/CMake naming, detail-namespace prohibition and non-goal scan clean")
