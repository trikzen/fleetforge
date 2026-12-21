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

namespace {

// Everything the main loop needs to remember between frames.
struct App {
    ff::Config config;
    ff::Simulation sim;
    ff::Renderer2D renderer;
    double unsimulatedSeconds = 0;  // real time that hasn't been turned into ticks yet
    bool paused = false;
    int speed = 1;                  // 1x, 5x, 20x...
};

// Keyboard: Space pauses and resumes, 1 / 2 / 3 pick a speed from the config.
void handleInput(App& app) {
    if (IsKeyPressed(KEY_SPACE)) {
        app.paused = !app.paused;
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

    // Controls, top right. This is the app's own state, not the simulation's,
    // so the app draws it rather than the renderer.
    const std::string status = (app.paused ? "PAUSED" : std::to_string(app.speed) + "x") +
                               "   Space: pause   1/2/3: speed";
    const int fontSize = 20;
    DrawText(status.c_str(), GetScreenWidth() - MeasureText(status.c_str(), fontSize) - 20, 14,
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
                ff::Renderer2D{}};

        InitWindow(config.windowWidth, config.windowHeight, "FleetForge");
        SetTargetFPS(config.targetFps);
        while (!WindowShouldClose()) {
            UpdateDrawFrame(app);
        }
        CloseWindow();
    } catch (const std::exception& error) {
        std::cerr << "FleetForge: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
