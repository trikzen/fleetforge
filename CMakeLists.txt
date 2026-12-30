cmake_minimum_required(VERSION 3.24)
project(fleetforge LANGUAGES C CXX)   # C is needed because raylib is written in C

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # lets VS Code find headers

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  if(EMSCRIPTEN)
    set(CMAKE_BUILD_TYPE Release)        # browser: small and fast to download
  else()
    set(CMAKE_BUILD_TYPE RelWithDebInfo) # optimised, but still debuggable
  endif()
endif()

# Turn this off to build only the non-graphical parts. raylib is then never downloaded.
option(FLEETFORGE_BUILD_APP "Build the raylib app" ON)
option(FLEETFORGE_BUILD_TESTS "Build the tests" ON)

# Browser build: configure with `emcmake cmake -S . -B build-web` (see CLAUDE.md).
if(EMSCRIPTEN)
  set(FLEETFORGE_BUILD_TESTS OFF CACHE BOOL "" FORCE)  # tests run on the desktop build
  set(PLATFORM Web CACHE STRING "" FORCE)               # tells raylib to target the browser
  # Our map loader reports errors with exceptions; Emscripten leaves them off unless asked.
  add_compile_options(-fexceptions)
  add_link_options(-fexceptions)
  # The 3D view needs WebGL 2, which is OpenGL ES 3.
  set(OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE)
endif()

# Our warnings. Linked only to our own targets, so raylib's code is left alone.
add_library(project_warnings INTERFACE)
target_compile_options(project_warnings INTERFACE -Wall -Wextra -Wpedantic)

# --- Engine: the simulation. Must never know about raylib. ---
add_library(engine STATIC
  engine/areas.cpp
  engine/batching.cpp
  engine/battery.cpp
  engine/breakdowns.cpp
  engine/fleet_planner.cpp
  engine/forecasting.cpp
  engine/map.cpp
  engine/min_cost_matching.cpp
  engine/pathfinding.cpp
  engine/popular_shelves.cpp
  engine/run_csv.cpp
  engine/run_stats.cpp
  engine/run_summary.cpp
  engine/run_timeline.cpp
  engine/simulation.cpp
  engine/stress_test.cpp
  engine/strategies/auction.cpp
  engine/strategies/global_auction.cpp
  engine/strategies/make_strategy.cpp
  engine/strategies/nearest_robot.cpp
  engine/strategies/route_to_shelf.cpp
  engine/travel_times.cpp
  engine/warehouse_scenario.cpp
  engine/yield_rule.cpp
  estimation/kalman.cpp)
target_include_directories(engine PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(engine PRIVATE project_warnings)

# --- Loaders: turn a file into a Map. ---
add_library(loaders STATIC
  loaders/text_map_loader.cpp)
target_link_libraries(loaders PUBLIC engine PRIVATE project_warnings)

# --- Map editor, the part without a window: painting, undo, checks, files. The page itself is
# added further down, with the app. ---
add_subdirectory(editor/core)

# --- Batch mode: many runs with no window, results to CSV. Desktop only. ---
if(NOT EMSCRIPTEN)
  find_package(Threads REQUIRED)  # batch runs simulations side by side
  add_executable(batch apps/batch/main.cpp)
  target_link_libraries(batch PRIVATE engine loaders Threads::Threads project_warnings)
endif()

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
    apps/app/axis.cpp
    apps/app/map_buttons.cpp
    apps/app/map_list.cpp
    apps/app/saved_runs.cpp
    apps/app/shortcuts.cpp
    apps/app/ui_layout.cpp
    editor/tests/boundary_test.cpp
    editor/tests/file_picker_test.cpp
    editor/tests/map_checks_test.cpp
    editor/tests/map_document_test.cpp
    editor/tests/map_files_test.cpp
    render/3d/brightness.cpp
    render/charger_facing.cpp
    render/floor_paint.cpp
    tests/areas_test.cpp
    tests/axis_test.cpp
    tests/batching_test.cpp
    tests/battery_test.cpp
    tests/breakdowns_test.cpp
    tests/brightness_test.cpp
    tests/fleet_planner_test.cpp
    tests/forecasting_test.cpp
    tests/global_auction_test.cpp
    tests/map_buttons_test.cpp
    tests/map_list_test.cpp
    tests/map_presets_test.cpp
    tests/pathfinding_test.cpp
    tests/popular_shelves_test.cpp
    tests/run_csv_test.cpp
    tests/run_stats_test.cpp
    tests/run_summary_test.cpp
    tests/run_timeline_test.cpp
    tests/saved_runs_test.cpp
    tests/screens_test.cpp
    tests/shortcuts_test.cpp
    tests/simulation_test.cpp
    tests/stress_test_test.cpp
    tests/event_log_test.cpp
    tests/charger_facing_test.cpp
    tests/floor_paint_test.cpp
    tests/strategy_test.cpp
    tests/traffic_test.cpp
    tests/travel_times_test.cpp
    tests/ui_layout_test.cpp)
  target_link_libraries(tests PRIVATE editor_core engine loaders GTest::gtest_main project_warnings)
  # So the tests find maps/ no matter where they are run from.
  target_compile_definitions(tests PRIVATE FLEETFORGE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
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
  # Under WSL (and other Wayland desktops) an X11 window is never told about the screen's 200%
  # scaling: it gets stretched and looks blurry. A Wayland window is told. It needs
  #   sudo apt install pkg-config libwayland-dev libxkbcommon-dev libdecor-0-plugin-1-cairo
  # and without those the window is X11, as before.
  if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN AND DEFINED ENV{WAYLAND_DISPLAY})
    find_package(PkgConfig QUIET)
    find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
    if(PkgConfig_FOUND AND WAYLAND_SCANNER_EXECUTABLE)
      pkg_check_modules(FLEETFORGE_WAYLAND QUIET
        wayland-client wayland-cursor wayland-egl xkbcommon)
    endif()
    if(FLEETFORGE_WAYLAND_FOUND)
      # raylib only handles the scaling right when X11 is left out.
      set(GLFW_BUILD_WAYLAND ON CACHE BOOL "" FORCE)
      set(GLFW_BUILD_X11 OFF CACHE BOOL "" FORCE)
      message(STATUS "Desktop window: Wayland, sharp on scaled screens")
    else()
      message(STATUS "Desktop window: X11 (install the Wayland packages for a sharp window)")
    endif()
  endif()
  FetchContent_MakeAvailable(raylib)

  # Drawing: the renderers, themes, text and screen scaling.
  add_library(render STATIC
    render/3d/brightness.cpp
    render/3d/camera_rig.cpp
    render/3d/gpu.cpp
    render/3d/look.cpp
    render/3d/renderer3d.cpp
    render/3d/scene.cpp
    render/3d/view3d.cpp
    render/charger_facing.cpp
    render/floor_paint.cpp
    render/full_screen.cpp
    render/graphics_card.cpp
    render/logo.cpp
    render/renderer.cpp
    render/renderer2d.cpp
    render/screen_scale.cpp
    render/text.cpp
    render/theme.cpp
    render/warehouse_renderer.cpp)
  target_link_libraries(render PUBLIC engine raylib PRIVATE project_warnings)
  # SYSTEM: no warnings about code inside raylib's own headers, such as raymath.h.
  target_include_directories(render SYSTEM PRIVATE ${raylib_SOURCE_DIR}/src)
  if(NOT EMSCRIPTEN)
    # GLFW, the window library inside raylib, for full screen (render/full_screen.cpp).
    target_include_directories(render SYSTEM PRIVATE ${raylib_SOURCE_DIR}/src/external/glfw/include)
  endif()

  # Buttons, sliders and cards, shared by every page of the app.
  add_library(widgets STATIC
    apps/app/cards.cpp
    apps/app/scroll_area.cpp
    apps/app/widgets.cpp)
  target_link_libraries(widgets PUBLIC render PRIVATE project_warnings)

  add_subdirectory(editor/ui)

  add_executable(app
    apps/app/analytics_tab.cpp
    apps/app/axis.cpp
    apps/app/charts.cpp
    apps/app/compare_page.cpp
    apps/app/control_panel.cpp
    apps/app/fps_counter.cpp
    apps/app/help_card.cpp
    apps/app/main.cpp
    apps/app/map_buttons.cpp
    apps/app/map_list.cpp
    apps/app/panel_divider.cpp
    apps/app/save_csv.cpp
    apps/app/saved_runs.cpp
    apps/app/scenario_pictures.cpp
    apps/app/setting_rows.cpp
    apps/app/shortcuts.cpp
    apps/app/ui_layout.cpp
    apps/app/view_switch.cpp
    apps/app/welcome.cpp)
  target_link_libraries(app PRIVATE editor_ui widgets render engine loaders raylib project_warnings)

  if(EMSCRIPTEN)
    # index.html + index.js + index.wasm + index.data (maps and fonts, packed for the browser).
    set_target_properties(app PROPERTIES OUTPUT_NAME index SUFFIX ".html")
    target_link_options(app PRIVATE
      "--preload-file=${PROJECT_SOURCE_DIR}/maps@/maps"
      "--preload-file=${PROJECT_SOURCE_DIR}/assets@/assets"
      "--shell-file=${PROJECT_SOURCE_DIR}/web/shell.html"
      "-sALLOW_MEMORY_GROWTH=1" "-sMIN_WEBGL_VERSION=2" "-sMAX_WEBGL_VERSION=2")
    set_property(TARGET app APPEND PROPERTY LINK_DEPENDS "${PROJECT_SOURCE_DIR}/web/shell.html"
      "${PROJECT_SOURCE_DIR}/web/favicon.svg")
    # The page's icon goes next to it.
    add_custom_command(TARGET app POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/web/favicon.svg" "$<TARGET_FILE_DIR:app>/favicon.svg")
  endif()
endif()
