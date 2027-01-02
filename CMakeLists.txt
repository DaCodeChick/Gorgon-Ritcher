cmake_minimum_required(VERSION 3.28)
project(GorgonRitcher VERSION 0.1.0 LANGUAGES C CXX)

option(CT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer on first-party targets" OFF)
option(CT_WARNINGS_AS_ERRORS "Treat first-party compiler warnings as errors" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Dependencies)
include(Documentation)
include(Formatting)
include(Naming)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

enable_testing()

add_library(ct_core STATIC
  src/core/status.cpp
)
add_library(ct::core ALIAS ct_core)
target_include_directories(ct_core PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
ct_configure_first_party_target(ct_core)

get_target_property(CT_CORE_LINK_LIBRARIES ct_core LINK_LIBRARIES)
if(CT_CORE_LINK_LIBRARIES)
  message(FATAL_ERROR "ct_core must not link platform or third-party dependencies: ${CT_CORE_LINK_LIBRARIES}")
endif()

add_library(ct_platform_sdl STATIC
  src/platform/sdl_lifecycle.cpp
)
add_library(ct::platform_sdl ALIAS ct_platform_sdl)
target_include_directories(ct_platform_sdl PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_platform_sdl PUBLIC ct::core PRIVATE ct_dependency_sdl3)
ct_configure_first_party_target(ct_platform_sdl)

add_executable(ct_app src/app/main.cpp)
set_target_properties(ct_app PROPERTIES OUTPUT_NAME gorgon-ritcher)
add_executable(ct::app ALIAS ct_app)
target_link_libraries(ct_app PRIVATE ct::platform_sdl ct::core)
ct_configure_first_party_target(ct_app)

add_executable(ct_m1_test_core tests/test_core.cpp)
target_link_libraries(ct_m1_test_core PRIVATE ct::core)
ct_configure_first_party_target(ct_m1_test_core)

add_executable(ct_m1_test_sdl3 tests/test_sdl3.cpp)
target_link_libraries(ct_m1_test_sdl3 PRIVATE ct::platform_sdl ct_dependency_sdl3)
ct_configure_first_party_target(ct_m1_test_sdl3)

add_executable(ct_m1_test_entt tests/test_entt.cpp)
target_link_libraries(ct_m1_test_entt PRIVATE ct_dependency_entt)
ct_configure_first_party_target(ct_m1_test_entt)

add_executable(ct_m1_test_luau tests/test_luau.cpp)
target_link_libraries(ct_m1_test_luau PRIVATE ct_dependency_luau)
ct_configure_first_party_target(ct_m1_test_luau)

add_test(NAME ct_m1_core_status COMMAND ct_m1_test_core)
add_test(NAME ct_m1_sdl3_lifecycle COMMAND ct_m1_test_sdl3)
add_test(NAME ct_m1_entt_integration COMMAND ct_m1_test_entt)
add_test(NAME ct_m1_luau_integration COMMAND ct_m1_test_luau)
add_test(NAME ct_m1_app_headless COMMAND ct_app --headless)
set_tests_properties(ct_m1_app_headless PROPERTIES PASS_REGULAR_EXPRESSION "foundation ready")
add_test(NAME ct_m1_boundary_checks
  COMMAND "${CMAKE_COMMAND}" "-DCT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/boundary_checks.cmake"
)

add_library(ct_content_model STATIC
  src/content/identity.cpp
  src/content/definition.cpp
  src/content/battle_definition.cpp
  src/content/campaign_definition.cpp
  src/content/field_definition.cpp
  src/content/presentation_definition.cpp
  src/content/script_definition.cpp
  src/content/resolved_content.cpp
)
add_library(ct::content_model ALIAS ct_content_model)
target_include_directories(ct_content_model PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_content_model PUBLIC ct::core)
ct_configure_first_party_target(ct_content_model)

get_target_property(CT_CONTENT_MODEL_LINK_LIBRARIES ct_content_model LINK_LIBRARIES)
foreach(dependency IN LISTS CT_CONTENT_MODEL_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::core")
    message(FATAL_ERROR "ct_content_model has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_content STATIC
  src/content/composition.cpp
  src/content/package.cpp
  src/content/resolver.cpp
)
add_library(ct::content ALIAS ct_content)
target_include_directories(ct_content PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_content PUBLIC ct::content_model)
ct_configure_first_party_target(ct_content)

get_target_property(CT_CONTENT_LINK_LIBRARIES ct_content LINK_LIBRARIES)
foreach(dependency IN LISTS CT_CONTENT_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::content_model")
    message(FATAL_ERROR "ct_content has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_content_io STATIC
  src/content_io/authored_content.cpp
)
add_library(ct::content_io ALIAS ct_content_io)
target_include_directories(ct_content_io PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_content_io PUBLIC ct::content)
ct_configure_first_party_target(ct_content_io)

get_target_property(CT_CONTENT_IO_LINK_LIBRARIES ct_content_io LINK_LIBRARIES)
foreach(dependency IN LISTS CT_CONTENT_IO_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::content")
    message(FATAL_ERROR "ct_content_io has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_presentation STATIC
  src/presentation/capability.cpp
  src/presentation/presentation.cpp
)
add_library(ct::presentation ALIAS ct_presentation)
target_include_directories(ct_presentation PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_presentation PUBLIC ct::content_model)
ct_configure_first_party_target(ct_presentation)

get_target_property(CT_PRESENTATION_LINK_LIBRARIES ct_presentation LINK_LIBRARIES)
foreach(dependency IN LISTS CT_PRESENTATION_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::content_model")
    message(FATAL_ERROR "ct_presentation has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_sim STATIC
  src/simulation/entity_store.cpp
  src/simulation/entity_store_access.cpp
  src/simulation/logical_time.cpp
  src/simulation/rng.cpp
  src/simulation/simulation.cpp
  src/simulation/simulation_state.cpp
  src/simulation/trace.cpp
)
add_library(ct::sim ALIAS ct_sim)
target_include_directories(ct_sim PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_sim PUBLIC ct::core ct::content_model PRIVATE ct_dependency_entt)
ct_configure_first_party_target(ct_sim)

get_target_property(CT_SIM_LINK_LIBRARIES ct_sim LINK_LIBRARIES)
foreach(dependency IN LISTS CT_SIM_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::core" AND NOT dependency STREQUAL "ct::content_model"
     AND NOT dependency STREQUAL "ct_dependency_entt")
    message(FATAL_ERROR "ct_sim has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_scripting STATIC
  src/scripting/event_runtime.cpp
  src/scripting/luau_infrastructure.cpp
  src/scripting/rule_runtime.cpp
)
add_library(ct::scripting ALIAS ct_scripting)
target_include_directories(ct_scripting PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_scripting PUBLIC ct::sim PRIVATE ct_dependency_luau)
ct_configure_first_party_target(ct_scripting)

get_target_property(CT_SCRIPTING_LINK_LIBRARIES ct_scripting LINK_LIBRARIES)
foreach(dependency IN LISTS CT_SCRIPTING_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct_dependency_luau")
    message(FATAL_ERROR "ct_scripting has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_field STATIC
  src/field/field_world.cpp
)
add_library(ct::field ALIAS ct_field)
target_include_directories(ct_field PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_field PUBLIC ct::sim PRIVATE ct_dependency_entt)
ct_configure_first_party_target(ct_field)

get_target_property(CT_FIELD_LINK_LIBRARIES ct_field LINK_LIBRARIES)
foreach(dependency IN LISTS CT_FIELD_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct_dependency_entt")
    message(FATAL_ERROR "ct_field has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_battle STATIC
  src/battle/battle_session.cpp
)
add_library(ct::battle ALIAS ct_battle)
target_include_directories(ct_battle PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_battle PUBLIC ct::sim ct::scripting PRIVATE ct_dependency_entt)
ct_configure_first_party_target(ct_battle)

get_target_property(CT_BATTLE_LINK_LIBRARIES ct_battle LINK_LIBRARIES)
foreach(dependency IN LISTS CT_BATTLE_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct::scripting"
     AND NOT dependency STREQUAL "ct::core" AND NOT dependency STREQUAL "ct::content_model"
     AND NOT dependency STREQUAL "ct_dependency_entt")
    message(FATAL_ERROR "ct_battle has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_library(ct_campaign STATIC
  src/campaign/campaign_session.cpp
)
add_library(ct::campaign ALIAS ct_campaign)
target_include_directories(ct_campaign PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
)
target_link_libraries(ct_campaign PUBLIC ct::sim ct::scripting ct::field ct::presentation ct::battle)
ct_configure_first_party_target(ct_campaign)

get_target_property(CT_CAMPAIGN_LINK_LIBRARIES ct_campaign LINK_LIBRARIES)
foreach(dependency IN LISTS CT_CAMPAIGN_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct::scripting"
     AND NOT dependency STREQUAL "ct::field" AND NOT dependency STREQUAL "ct::presentation"
     AND NOT dependency STREQUAL "ct::battle")
    message(FATAL_ERROR "ct_campaign has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_executable(ct_headless tools/headless/main.cpp)
set_target_properties(ct_headless PROPERTIES OUTPUT_NAME gorgon-ritcher-headless)
add_executable(ct::headless ALIAS ct_headless)
target_link_libraries(ct_headless PRIVATE ct::sim ct::content ct::campaign ct::content_io ct::scripting ct::field ct::battle ct::presentation)
ct_configure_first_party_target(ct_headless)

get_target_property(CT_HEADLESS_LINK_LIBRARIES ct_headless LINK_LIBRARIES)
foreach(dependency IN LISTS CT_HEADLESS_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct::content"
     AND NOT dependency STREQUAL "ct::core" AND NOT dependency STREQUAL "ct::content_model"
     AND NOT dependency STREQUAL "ct::campaign" AND NOT dependency STREQUAL "ct::content_io"
     AND NOT dependency STREQUAL "ct::scripting" AND NOT dependency STREQUAL "ct::field"
     AND NOT dependency STREQUAL "ct::battle" AND NOT dependency STREQUAL "ct::presentation")
    message(FATAL_ERROR "ct_headless has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_executable(ct_m2_test_time_ordering tests/test_m2_time_ordering.cpp)
target_link_libraries(ct_m2_test_time_ordering PRIVATE ct::sim ct::content ct::core)
ct_configure_first_party_target(ct_m2_test_time_ordering)

add_executable(ct_m2_test_rng_arithmetic tests/test_m2_rng_arithmetic.cpp)
target_link_libraries(ct_m2_test_rng_arithmetic PRIVATE ct::sim ct::core)
ct_configure_first_party_target(ct_m2_test_rng_arithmetic)

add_executable(ct_m2_test_state_entity tests/test_m2_state_entity.cpp)
target_link_libraries(ct_m2_test_state_entity PRIVATE ct::sim ct::content ct::core)
ct_configure_first_party_target(ct_m2_test_state_entity)

add_executable(ct_m2_test_reproducibility tests/test_m2_reproducibility.cpp)
target_link_libraries(ct_m2_test_reproducibility PRIVATE ct::sim ct::content ct::core)
ct_configure_first_party_target(ct_m2_test_reproducibility)

add_test(NAME ct_m2_time_ordering COMMAND ct_m2_test_time_ordering)
add_test(NAME ct_m2_rng_arithmetic COMMAND ct_m2_test_rng_arithmetic)
add_test(NAME ct_m2_state_entity COMMAND ct_m2_test_state_entity)
add_test(NAME ct_m2_reproducibility COMMAND ct_m2_test_reproducibility)
add_test(NAME ct_m2_headless_runner COMMAND ct_headless --ticks 8 --seed 42)
set_tests_properties(ct_m2_headless_runner PROPERTIES
  PASS_REGULAR_EXPRESSION "gorgon-ritcher-headless: deterministic core")
add_test(NAME ct_m2_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/headless_runner_check.cmake"
)

add_executable(ct_m2_perf_check tools/perf/m2_perf_check.cpp)
target_link_libraries(ct_m2_perf_check PRIVATE ct::sim ct::content ct::core)
if(NOT CT_ENABLE_SANITIZERS)
  target_compile_definitions(ct_m2_perf_check PRIVATE CT_PERF_COUNT_ALLOCATIONS=1)
endif()
ct_configure_first_party_target(ct_m2_perf_check)
add_test(NAME ct_m2_perf_smoke COMMAND ct_m2_perf_check --quick)
set_tests_properties(ct_m2_perf_smoke PROPERTIES PASS_REGULAR_EXPRESSION "summary=ok")

add_executable(ct_m3_test_identity tests/test_m3_identity.cpp)
target_link_libraries(ct_m3_test_identity PRIVATE ct::content ct::content_model ct::core)
ct_configure_first_party_target(ct_m3_test_identity)

add_executable(ct_m3_test_resolution tests/test_m3_resolution.cpp)
target_link_libraries(ct_m3_test_resolution PRIVATE ct::content ct::content_model ct::core)
ct_configure_first_party_target(ct_m3_test_resolution)

add_executable(ct_m3_test_composition tests/test_m3_composition.cpp)
target_link_libraries(ct_m3_test_composition PRIVATE ct::content ct::content_model ct::core)
ct_configure_first_party_target(ct_m3_test_composition)

add_executable(ct_m3_test_resolved_content tests/test_m3_resolved_content.cpp)
target_link_libraries(ct_m3_test_resolved_content PRIVATE ct::content ct::content_model ct::core)
ct_configure_first_party_target(ct_m3_test_resolved_content)

add_executable(ct_m3_test_m2_integration tests/test_m3_m2_integration.cpp)
target_link_libraries(ct_m3_test_m2_integration PRIVATE ct::sim ct::content ct::core)
ct_configure_first_party_target(ct_m3_test_m2_integration)

add_test(NAME ct_m3_identity COMMAND ct_m3_test_identity)
add_test(NAME ct_m3_resolution COMMAND ct_m3_test_resolution)
add_test(NAME ct_m3_composition COMMAND ct_m3_test_composition)
add_test(NAME ct_m3_resolved_content COMMAND ct_m3_test_resolved_content)
add_test(NAME ct_m3_m2_integration COMMAND ct_m3_test_m2_integration)

add_executable(ct_m3_content_demo tools/m3_content_demo.cpp)
target_link_libraries(ct_m3_content_demo PRIVATE ct::content ct::core)
ct_configure_first_party_target(ct_m3_content_demo)
add_test(NAME ct_m3_content_demo COMMAND ct_m3_content_demo)
set_tests_properties(ct_m3_content_demo PROPERTIES PASS_REGULAR_EXPRESSION "m3-content-demo: resolved")
add_test(NAME ct_m3_content_demo_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_M3_DEMO=$<TARGET_FILE:ct_m3_content_demo>"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m3_demo_check.cmake"
)

add_executable(ct_m4_test_authored_content tests/test_m4_authored_content.cpp)
target_link_libraries(ct_m4_test_authored_content PRIVATE ct::content_io ct::campaign ct::content ct::core)
target_compile_definitions(ct_m4_test_authored_content PRIVATE
  CT_M4_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/aurora_expedition")
ct_configure_first_party_target(ct_m4_test_authored_content)

add_executable(ct_m4_test_campaign tests/test_m4_campaign.cpp)
target_link_libraries(ct_m4_test_campaign PRIVATE ct::campaign ct::content_io ct::content ct::core)
target_compile_definitions(ct_m4_test_campaign PRIVATE
  CT_M4_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/aurora_expedition")
ct_configure_first_party_target(ct_m4_test_campaign)

add_test(NAME ct_m4_authored_content COMMAND ct_m4_test_authored_content)
set_tests_properties(ct_m4_authored_content PROPERTIES
  PASS_REGULAR_EXPRESSION "m4-authored-content: all checks passed")
add_test(NAME ct_m4_campaign COMMAND ct_m4_test_campaign)
set_tests_properties(ct_m4_campaign PROPERTIES
  PASS_REGULAR_EXPRESSION "m4-campaign: all checks passed")
add_test(NAME ct_m4_headless_campaign
  COMMAND ct_headless --campaign-root "${CMAKE_CURRENT_SOURCE_DIR}/campaigns/aurora_expedition"
          --campaign-id aurora.expedition:campaign.definition/aurora_expedition --seed 42
          --input scout_tide --input gather --input prepare --input climb --input raise_beacon)
set_tests_properties(ct_m4_headless_campaign PROPERTIES
  PASS_REGULAR_EXPRESSION "outcome=aurora.expedition:campaign.outcome/dawn_discovery")
add_test(NAME ct_m4_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          "-DCT_CAMPAIGN_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/aurora_expedition"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m4_campaign_check.cmake"
)

add_executable(ct_shared_utilities_test tests/test_shared_utilities.cpp)
target_link_libraries(ct_shared_utilities_test PRIVATE ct::content ct::core)
ct_configure_first_party_target(ct_shared_utilities_test)
add_test(NAME ct_shared_utilities COMMAND ct_shared_utilities_test)

add_executable(ct_m5_test_runtime tests/test_m5_runtime.cpp)
target_link_libraries(ct_m5_test_runtime PRIVATE ct::scripting ct::campaign ct::content_io ct::content ct::core)
ct_configure_first_party_target(ct_m5_test_runtime)
add_test(NAME ct_m5_runtime COMMAND ct_m5_test_runtime)
set_tests_properties(ct_m5_runtime PROPERTIES PASS_REGULAR_EXPRESSION "m5-runtime: all checks passed")
add_executable(ct_m5_test_content tests/test_m5_content.cpp)
target_link_libraries(ct_m5_test_content PRIVATE ct::content_io ct::content ct::core)
ct_configure_first_party_target(ct_m5_test_content)
add_test(NAME ct_m5_content COMMAND ct_m5_test_content)
set_tests_properties(ct_m5_content PROPERTIES PASS_REGULAR_EXPRESSION "m5-content: all checks passed")
add_executable(ct_m5_test_campaign tests/test_m5_campaign.cpp)
target_link_libraries(ct_m5_test_campaign PRIVATE ct::campaign ct::content_io ct::content ct::core)
target_compile_definitions(ct_m5_test_campaign PRIVATE
  CT_M5_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/scripted_expedition"
  CT_M4_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/aurora_expedition")
ct_configure_first_party_target(ct_m5_test_campaign)
add_test(NAME ct_m5_campaign COMMAND ct_m5_test_campaign)
set_tests_properties(ct_m5_campaign PROPERTIES PASS_REGULAR_EXPRESSION "m5-campaign: all checks passed")
add_test(NAME ct_m5_headless_demo COMMAND ct_headless
  --campaign-root "${CMAKE_CURRENT_SOURCE_DIR}/campaigns/scripted_expedition"
  --campaign-id "scripted.expedition:campaign.definition/expedition" --seed 42
  --grant "scripted.expedition:script.definition/beacon_ritual=state.read,state.write,actor.inspect,rng.draw,wait.request,time.read"
  --grant "scripted.expedition:script.definition/tide_probe=state.read"
  --grant "scripted.expedition:script.definition/echo_parent=state.read,event.emit"
  --grant "scripted.expedition:script.definition/echo_child=state.write"
  --event scripted_denied --event scripted_fault --event-actor scripted_ritual --event scripted_echo
  --advance 1 --input scout --advance 1 --advance 1 --input pack)
set_tests_properties(ct_m5_headless_demo PROPERTIES
  PASS_REGULAR_EXPRESSION "campaign_state counter=scripted.expedition:campaign.counter/supplies value=5")
add_test(NAME ct_m5_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          "-DCT_CAMPAIGN_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/scripted_expedition"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m5_demo_check.cmake"
)

add_executable(ct_m6_test_field tests/test_m6_field.cpp)
target_link_libraries(ct_m6_test_field PRIVATE ct::campaign ct::field ct::content_io ct::content ct::scripting ct::core)
target_compile_definitions(ct_m6_test_field PRIVATE
  CT_M6_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/field_slice")
ct_configure_first_party_target(ct_m6_test_field)
add_test(NAME ct_m6_field COMMAND ct_m6_test_field)
set_tests_properties(ct_m6_field PROPERTIES PASS_REGULAR_EXPRESSION "m6-field: all checks passed")
add_test(NAME ct_m6_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          "-DCT_CAMPAIGN_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/field_slice"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m6_demo_check.cmake"
)

add_executable(ct_m7_test_presentation tests/test_m7_presentation.cpp)
target_link_libraries(ct_m7_test_presentation PRIVATE ct::campaign ct::field ct::content_io ct::content
  ct::scripting ct::presentation ct::core)
target_compile_definitions(ct_m7_test_presentation PRIVATE
  CT_M7_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/presentation_slice")
ct_configure_first_party_target(ct_m7_test_presentation)
add_test(NAME ct_m7_presentation COMMAND ct_m7_test_presentation)
set_tests_properties(ct_m7_presentation PROPERTIES PASS_REGULAR_EXPRESSION "m7-presentation: all checks passed")
add_executable(ct_m8_test_battle tests/test_m8_battle.cpp)
target_link_libraries(ct_m8_test_battle PRIVATE ct::battle ct::campaign ct::field ct::presentation
  ct::content_io ct::content ct::scripting ct::core)
target_compile_definitions(ct_m8_test_battle PRIVATE
  CT_M8_CT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_ct_slice"
  CT_M8_CIVIC_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_civic_slice"
  CT_M8_FIELD_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/field_slice"
  CT_M7_CAMPAIGN_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/presentation_slice")
ct_configure_first_party_target(ct_m8_test_battle)
add_test(NAME ct_m8_battle COMMAND ct_m8_test_battle)
set_tests_properties(ct_m8_battle PROPERTIES PASS_REGULAR_EXPRESSION "m8-battle: all checks passed")
add_test(NAME ct_m8_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          "-DCT_CT_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_ct_slice"
          "-DCT_CIVIC_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_civic_slice"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m8_demo_check.cmake"
)
add_executable(ct_m8_budget tools/m8_budget/main.cpp)
target_link_libraries(ct_m8_budget PRIVATE ct::battle ct::content_io ct::content ct::scripting ct::core)
target_compile_definitions(ct_m8_budget PRIVATE
  CT_M8_CT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_ct_slice"
  CT_M8_CIVIC_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/campaigns/battle_civic_slice")
ct_configure_first_party_target(ct_m8_budget)
add_test(NAME ct_m8_budget COMMAND ct_m8_budget)
set_tests_properties(ct_m8_budget PROPERTIES PASS_REGULAR_EXPRESSION "m8-budget: all measurements completed")
add_test(NAME ct_m7_headless_reproducibility
  COMMAND "${CMAKE_COMMAND}" "-DCT_HEADLESS=$<TARGET_FILE:ct_headless>"
          "-DCT_CAMPAIGN_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/campaigns/presentation_slice"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/m7_demo_check.cmake"
)
