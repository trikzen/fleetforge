cmake_minimum_required(VERSION 3.24)
project(fleetforge LANGUAGES C CXX)   # C is needed because raylib is written in C

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # lets VS Code find headers

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo) # optimised, but still debuggable
endif()

# Turn this off to build only the non-graphical parts. raylib is then never downloaded.
option(FLEETFORGE_BUILD_APP "Build the raylib app" ON)
option(FLEETFORGE_BUILD_TESTS "Build the tests" ON)

# Our warnings. Linked only to our own targets, so raylib's code is left alone.
add_library(project_warnings INTERFACE)
target_compile_options(project_warnings INTERFACE -Wall -Wextra -Wpedantic)

# --- Engine: the simulation. Must never know about raylib. ---
add_library(engine STATIC
  engine/map.cpp
  engine/pathfinding.cpp
  engine/simulation.cpp
  engine/warehouse_scenario.cpp)
target_include_directories(engine PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(engine PRIVATE project_warnings)

# --- Loaders: turn a file into a Map. ---
add_library(loaders STATIC
  loaders/text_map_loader.cpp)
target_link_libraries(loaders PUBLIC engine PRIVATE project_warnings)

include(FetchContent)

# --- Tests: engine only, no window. Run with: ctest --test-dir build ---
if(FLEETFORGE_BUILD_TESTS)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(tests
    tests/pathfinding_test.cpp
    tests/simulation_test.cpp
    tests/event_log_test.cpp)
  target_link_libraries(tests PRIVATE engine GTest::gtest_main project_warnings)
  include(GoogleTest)
  gtest_discover_tests(tests)
endif()

# --- App: window and drawing. The only part that links raylib. ---
if(FLEETFORGE_BUILD_APP)
  FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 6.2          # fixed version, so every build gets the same raylib
    GIT_SHALLOW TRUE)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(raylib)

  add_executable(app
    apps/app/main.cpp
    render/renderer2d.cpp)
  target_link_libraries(app PRIVATE engine loaders raylib project_warnings)
endif()
