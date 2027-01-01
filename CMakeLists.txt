cmake_minimum_required(VERSION 3.28)
project(GorgonRitcher VERSION 0.1.0 LANGUAGES C CXX)

option(CT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer on first-party targets" OFF)
option(CT_WARNINGS_AS_ERRORS "Treat first-party compiler warnings as errors" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Dependencies)
include(Documentation)
include(Formatting)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

enable_testing()

add_library(ct_core STATIC
  engine/src/status.cpp
)
add_library(ct::core ALIAS ct_core)
target_include_directories(ct_core PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/engine/include>"
)
ct_configure_first_party_target(ct_core)

get_target_property(CT_CORE_LINK_LIBRARIES ct_core LINK_LIBRARIES)
if(CT_CORE_LINK_LIBRARIES)
  message(FATAL_ERROR "ct_core must not link platform or third-party dependencies: ${CT_CORE_LINK_LIBRARIES}")
endif()

add_library(ct_platform_sdl STATIC
  platform/src/sdl_lifecycle.cpp
)
add_library(ct::platform_sdl ALIAS ct_platform_sdl)
target_include_directories(ct_platform_sdl PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/platform/include>"
)
target_link_libraries(ct_platform_sdl PUBLIC ct::core PRIVATE ct_dependency_sdl3)
ct_configure_first_party_target(ct_platform_sdl)

add_executable(ct_app app/main.cpp)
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

add_library(ct_sim STATIC
  simulation/src/entity_store.cpp
  simulation/src/entity_store_access.cpp
  simulation/src/logical_time.cpp
  simulation/src/rng.cpp
  simulation/src/simulation.cpp
  simulation/src/simulation_state.cpp
  simulation/src/trace.cpp
)
add_library(ct::sim ALIAS ct_sim)
target_include_directories(ct_sim PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/simulation/include>"
)
target_link_libraries(ct_sim PUBLIC ct::core PRIVATE ct_dependency_entt)
ct_configure_first_party_target(ct_sim)

get_target_property(CT_SIM_LINK_LIBRARIES ct_sim LINK_LIBRARIES)
foreach(dependency IN LISTS CT_SIM_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::core" AND NOT dependency STREQUAL "ct_dependency_entt")
    message(FATAL_ERROR "ct_sim has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_executable(ct_headless tools/headless/main.cpp)
set_target_properties(ct_headless PROPERTIES OUTPUT_NAME gorgon-ritcher-headless)
add_executable(ct::headless ALIAS ct_headless)
target_link_libraries(ct_headless PRIVATE ct::sim)
ct_configure_first_party_target(ct_headless)

get_target_property(CT_HEADLESS_LINK_LIBRARIES ct_headless LINK_LIBRARIES)
foreach(dependency IN LISTS CT_HEADLESS_LINK_LIBRARIES)
  if(NOT dependency STREQUAL "ct::sim" AND NOT dependency STREQUAL "ct::core")
    message(FATAL_ERROR "ct_headless has an unauthorized link dependency: ${dependency}")
  endif()
endforeach()

add_executable(ct_m2_test_time_ordering tests/test_m2_time_ordering.cpp)
target_link_libraries(ct_m2_test_time_ordering PRIVATE ct::sim ct::core)
ct_configure_first_party_target(ct_m2_test_time_ordering)

add_executable(ct_m2_test_rng_arithmetic tests/test_m2_rng_arithmetic.cpp)
target_link_libraries(ct_m2_test_rng_arithmetic PRIVATE ct::sim ct::core)
ct_configure_first_party_target(ct_m2_test_rng_arithmetic)

add_executable(ct_m2_test_state_entity tests/test_m2_state_entity.cpp)
target_link_libraries(ct_m2_test_state_entity PRIVATE ct::sim ct::core)
ct_configure_first_party_target(ct_m2_test_state_entity)

add_executable(ct_m2_test_reproducibility tests/test_m2_reproducibility.cpp)
target_link_libraries(ct_m2_test_reproducibility PRIVATE ct::sim ct::core)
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
target_link_libraries(ct_m2_perf_check PRIVATE ct::sim ct::core)
if(NOT CT_ENABLE_SANITIZERS)
  target_compile_definitions(ct_m2_perf_check PRIVATE CT_PERF_COUNT_ALLOCATIONS=1)
endif()
ct_configure_first_party_target(ct_m2_perf_check)
add_test(NAME ct_m2_perf_smoke COMMAND ct_m2_perf_check --quick)
set_tests_properties(ct_m2_perf_smoke PROPERTIES PASS_REGULAR_EXPRESSION "summary=ok")
