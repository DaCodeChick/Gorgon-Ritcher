cmake_minimum_required(VERSION 3.28)
project(GorgonRitcher VERSION 0.1.0 LANGUAGES C CXX)

option(GORGON_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer on first-party targets" OFF)
option(GORGON_WARNINGS_AS_ERRORS "Treat first-party compiler warnings as errors" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Dependencies)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

enable_testing()

add_library(gorgon_core STATIC
  engine/src/status.cpp
)
add_library(gorgon::core ALIAS gorgon_core)
target_include_directories(gorgon_core PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/engine/include>"
)
gorgon_configure_first_party_target(gorgon_core)

get_target_property(GORGON_CORE_LINK_LIBRARIES gorgon_core LINK_LIBRARIES)
if(GORGON_CORE_LINK_LIBRARIES)
  message(FATAL_ERROR "gorgon_core must not link platform or third-party dependencies: ${GORGON_CORE_LINK_LIBRARIES}")
endif()

add_library(gorgon_platform_sdl STATIC
  platform/src/sdl_lifecycle.cpp
)
add_library(gorgon::platform_sdl ALIAS gorgon_platform_sdl)
target_include_directories(gorgon_platform_sdl PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/platform/include>"
)
target_link_libraries(gorgon_platform_sdl PUBLIC gorgon::core PRIVATE SDL3::SDL3)
gorgon_configure_first_party_target(gorgon_platform_sdl)

add_executable(gorgon app/main.cpp)
target_link_libraries(gorgon PRIVATE gorgon::platform_sdl gorgon::core)
gorgon_configure_first_party_target(gorgon)

add_executable(gorgon_m1_test_core tests/test_core.cpp)
target_link_libraries(gorgon_m1_test_core PRIVATE gorgon::core)
gorgon_configure_first_party_target(gorgon_m1_test_core)

add_executable(gorgon_m1_test_sdl3 tests/test_sdl3.cpp)
target_link_libraries(gorgon_m1_test_sdl3 PRIVATE gorgon::platform_sdl SDL3::SDL3)
gorgon_configure_first_party_target(gorgon_m1_test_sdl3)

add_executable(gorgon_m1_test_entt tests/test_entt.cpp)
target_link_libraries(gorgon_m1_test_entt PRIVATE EnTT::EnTT)
gorgon_configure_first_party_target(gorgon_m1_test_entt)

add_executable(gorgon_m1_test_luau tests/test_luau.cpp)
target_link_libraries(gorgon_m1_test_luau PRIVATE Luau.Compiler Luau.VM)
gorgon_configure_first_party_target(gorgon_m1_test_luau)

add_test(NAME gorgon_m1_core_status COMMAND gorgon_m1_test_core)
add_test(NAME gorgon_m1_sdl3_lifecycle COMMAND gorgon_m1_test_sdl3)
add_test(NAME gorgon_m1_entt_integration COMMAND gorgon_m1_test_entt)
add_test(NAME gorgon_m1_luau_integration COMMAND gorgon_m1_test_luau)
add_test(NAME gorgon_m1_app_headless COMMAND gorgon --headless)
set_tests_properties(gorgon_m1_app_headless PROPERTIES PASS_REGULAR_EXPRESSION "foundation ready")
add_test(NAME gorgon_m1_boundary_checks
  COMMAND "${CMAKE_COMMAND}" "-DGORGON_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/boundary_checks.cmake"
)
