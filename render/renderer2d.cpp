#include "render/renderer2d.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "raylib.h"

namespace ff {

namespace {

constexpr int kMargin = 20;     // empty space around the map, in pixels
constexpr int kTopBar = 64;     // room above the map for two lines of text
constexpr int kFontSize = 20;

Color colourOf(Cell cell) {
    switch (cell) {
        case Cell::Floor:   return RAYWHITE;
        case Cell::Wall:    return DARKGRAY;
        case Cell::Shelf:   return LIGHTGRAY;
        case Cell::DropOff: return GREEN;
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

// Shelf colour for an order: flashing orange while no robot has it, steady yellow once one does.
Color colourOf(const Order& order, bool flashOn) {
    if (order.status == OrderStatus::Waiting) {
        return flashOn ? ORANGE : LIGHTGRAY;
    }
    return GOLD;
}

}  // namespace

void Renderer2D::draw(const Simulation& sim, float alpha) const {
    const Map& map = sim.map();

    // Use the biggest square cells that fit the window, then centre the map below the top bar.
    const int cellSize =
        std::max(1, std::min((GetScreenWidth() - 2 * kMargin) / map.width(),
                             (GetScreenHeight() - 2 * kMargin - kTopBar) / map.height()));
    const int left = (GetScreenWidth() - cellSize * map.width()) / 2;
    const int top = kTopBar + (GetScreenHeight() - kTopBar - cellSize * map.height()) / 2;
    const int gap = cellSize > 4 ? 1 : 0;  // thin grid line between cells

    const auto drawCell = [&](GridPos p, Color colour) {
        DrawRectangle(left + p.x * cellSize, top + p.y * cellSize, cellSize - gap, cellSize - gap,
                      colour);
    };
    // Centre of a cell in pixels. x and y are floats so robots can sit between cells.
    const auto centre = [&](float x, float y) {
        return Vector2{left + (x + 0.5f) * cellSize, top + (y + 0.5f) * cellSize};
    };

    ClearBackground(BLACK);

    // 1. The map.
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            drawCell({x, y}, colourOf(map.at(x, y)));
        }
    }

    // 2. Shelves with orders on top. Picked-up orders have left the shelf, so it stays grey.
    const bool flashOn = std::fmod(GetTime(), 0.6) < 0.3;  // on for 0.3 s, off for 0.3 s
    for (const Order& order : sim.orders()) {
        if (order.status != OrderStatus::PickedUp) {
            drawCell(order.shelf, colourOf(order, flashOn));
        }
    }

    // 3. Robots, with the rest of their route as small dots.
    for (const Agent& agent : sim.agents()) {
        for (std::size_t i = agent.nextStep; i < agent.path.size(); ++i) {
            const GridPos p = agent.path[i];
            DrawCircleV(centre(static_cast<float>(p.x), static_cast<float>(p.y)),
                        cellSize * 0.06f, SKYBLUE);
        }

        // Interpolation: prev + (curr - prev) * alpha.
        const float x = agent.previous.x + (agent.current.x - agent.previous.x) * alpha;
        const float y = agent.previous.y + (agent.current.y - agent.previous.y) * alpha;
        const Vector2 at = centre(x, y);

        const Color body = agent.blocked ? RED : agent.isCarrying() ? DARKBLUE : BLUE;
        DrawCircleV(at, cellSize * 0.38f, body);
        if (agent.isCarrying()) {
            const float box = cellSize * 0.3f;
            DrawRectangleV({at.x - box / 2, at.y - box / 2}, {box, box}, YELLOW);
        }
    }

    // 4. Counters.
    int waiting = 0;
    for (const Order& order : sim.orders()) {
        waiting += order.status == OrderStatus::Waiting ? 1 : 0;
    }
    const std::string text = "Delivered " + std::to_string(sim.ordersDelivered()) +
                             "   Waiting " + std::to_string(waiting) +
                             "   Busy " + std::to_string(sim.orders().size() - waiting) +
                             "   Tick " + std::to_string(sim.tick());
    DrawText(text.c_str(), kMargin, 10, kFontSize, RAYWHITE);
    const std::string strategy = "Strategy: " + sim.strategy().name();
    DrawText(strategy.c_str(), kMargin, 36, kFontSize, SKYBLUE);
}

}  // namespace ff
