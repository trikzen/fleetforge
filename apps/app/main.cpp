#include <algorithm>
#include <exception>
#include <iostream>

#include "engine/config.hpp"
#include "engine/simulation.hpp"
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
};

// One frame: update once, draw once, return. The browser build will call this itself.
void UpdateDrawFrame(App& app) {
    const double tickSeconds = 1.0 / app.config.ticksPerSecond;

    app.unsimulatedSeconds +=
        std::min(static_cast<double>(GetFrameTime()), app.config.maxFrameSeconds);
    while (app.unsimulatedSeconds >= tickSeconds) {
        app.sim.step();
        app.unsimulatedSeconds -= tickSeconds;
    }

    // How far we are towards the next tick, from 0 to 1, for smooth movement.
    const auto alpha = static_cast<float>(app.unsimulatedSeconds / tickSeconds);

    BeginDrawing();
    app.renderer.draw(app.sim, alpha);
    EndDrawing();
}

}  // namespace

int main() {
    try {
        const ff::Config config;
        // Load the map before opening a window, so a bad map gives a clear error.
        App app{config, ff::Simulation(ff::loadTextMap(config.mapPath), config), ff::Renderer2D{}};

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
