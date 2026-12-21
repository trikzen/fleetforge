#include <algorithm>
#include <exception>
#include <iostream>
#include <memory>
#include <string>

#include "engine/config.hpp"
#include "engine/simulation.hpp"
#include "engine/warehouse_scenario.hpp"
#include "loaders/text_map_loader.hpp"
#include "raylib.h"
#include "render/renderer2d.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

namespace {

// Everything the main loop needs to remember between frames.
struct App {
    ff::Config config;
    ff::Simulation sim;
    ff::Renderer2D renderer;
    double unsimulatedSeconds = 0;  // real time that hasn't been turned into ticks yet
    bool paused = false;
    int speed = 1;                  // 1x, 5x, 20x...
    ff::StrategyKind strategy;      // which one is running, so S can switch to the other
};

// Keyboard: Space pauses and resumes, 1 / 2 / 3 pick a speed from the config,
// S switches between the nearest-robot and auction strategies.
void handleInput(App& app) {
    if (IsKeyPressed(KEY_SPACE)) {
        app.paused = !app.paused;
    }
    if (IsKeyPressed(KEY_S)) {
        app.strategy = app.strategy == ff::StrategyKind::Auction ? ff::StrategyKind::NearestRobot
                                                                 : ff::StrategyKind::Auction;
        app.sim.setStrategy(app.strategy);
    }
    const int speedKeys[] = {KEY_ONE, KEY_TWO, KEY_THREE};
    for (std::size_t i = 0; i < app.config.speeds.size(); ++i) {
        if (IsKeyPressed(speedKeys[i])) {
            app.speed = app.config.speeds[i];
        }
    }
}

// One frame: update once, draw once, return. The browser build will call this itself.
void UpdateDrawFrame(App& app) {
    handleInput(app);

    // At 5x a tick lasts a fifth as long, so the same frame time fits 5 times as many ticks.
    // Only the state after the last one gets drawn.
    const double tickSeconds = 1.0 / (app.config.ticksPerSecond * app.speed);
    if (!app.paused) {
        app.unsimulatedSeconds +=
            std::min(static_cast<double>(GetFrameTime()), app.config.maxFrameSeconds);
        while (app.unsimulatedSeconds >= tickSeconds) {
            app.sim.step();
            app.unsimulatedSeconds -= tickSeconds;
        }
    }

    // How far we are towards the next tick, from 0 to 1, for smooth movement.
    const auto alpha = static_cast<float>(app.unsimulatedSeconds / tickSeconds);

    BeginDrawing();
    app.renderer.draw(app.sim, alpha);

    // Controls, second line, on the right. This is the app's own state, not the simulation's,
    // so the app draws it rather than the renderer.
    const std::string status = (app.paused ? "PAUSED" : std::to_string(app.speed) + "x") +
                               "  Space pause  1/2/3 speed  S strategy";
    const int fontSize = 20;
    DrawText(status.c_str(), GetScreenWidth() - MeasureText(status.c_str(), fontSize) - 20, 36,
             fontSize, app.paused ? ORANGE : GRAY);
    EndDrawing();
}

}  // namespace

int main() {
    try {
        const ff::Config config;
        // Load the map before opening a window, so a bad map gives a clear error.
        App app{config,
                ff::Simulation(ff::loadTextMap(config.mapPath),
                               std::make_unique<ff::WarehouseScenario>(), config),
                ff::Renderer2D{},
                0,
                false,
                1,
                config.strategy};

        InitWindow(config.windowWidth, config.windowHeight, "FleetForge");
#if defined(__EMSCRIPTEN__)
        // In a browser tab a while loop would freeze the page. Instead the browser calls
        // UpdateDrawFrame once per screen refresh. 0 = the screen's own rate; 1 = never return
        // from here, so `app` stays alive. The lambda has no captures, so it converts to the
        // plain C function pointer emscripten wants; `app` reaches it through the void*.
        emscripten_set_main_loop_arg([](void* data) { UpdateDrawFrame(*static_cast<App*>(data)); },
                                     &app, 0, 1);
#else
        SetTargetFPS(config.targetFps);
        while (!WindowShouldClose()) {
            UpdateDrawFrame(app);
        }
        CloseWindow();
#endif
    } catch (const std::exception& error) {
        std::cerr << "FleetForge: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
