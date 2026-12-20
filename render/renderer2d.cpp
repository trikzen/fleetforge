#include "render/renderer2d.hpp"

#include <algorithm>

#include "raylib.h"

namespace ff {

namespace {

constexpr int kMargin = 20;  // empty space around the map, in pixels

Color colourOf(Cell cell) {
    switch (cell) {
        case Cell::Floor:   return RAYWHITE;
        case Cell::Wall:    return DARKGRAY;
        case Cell::Shelf:   return LIGHTGRAY;
        case Cell::DropOff: return GREEN;
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

}  // namespace

void Renderer2D::draw(const Simulation& sim, float alpha) const {
    const Map& map = sim.map();

    // Use the biggest square cells that fit the window, then centre the map.
    const int cellSize = std::max(1, std::min((GetScreenWidth() - 2 * kMargin) / map.width(),
                                              (GetScreenHeight() - 2 * kMargin) / map.height()));
    const int left = (GetScreenWidth() - cellSize * map.width()) / 2;
    const int top = (GetScreenHeight() - cellSize * map.height()) / 2;
    const int gap = cellSize > 4 ? 1 : 0;  // thin grid line between cells

    ClearBackground(BLACK);
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            DrawRectangle(left + x * cellSize, top + y * cellSize, cellSize - gap, cellSize - gap,
                          colourOf(map.at(x, y)));
        }
    }

    // Centre of a cell in pixels. x and y are floats so robots can sit between cells.
    const auto centre = [&](float x, float y) {
        return Vector2{left + (x + 0.5f) * cellSize, top + (y + 0.5f) * cellSize};
    };

    for (const Agent& agent : sim.agents()) {
        // The rest of the planned route, as small dots, and the target as an outline.
        for (std::size_t i = agent.nextStep; i < agent.path.size(); ++i) {
            const GridPos p = agent.path[i];
            DrawCircleV(centre(static_cast<float>(p.x), static_cast<float>(p.y)), cellSize * 0.08f,
                        SKYBLUE);
        }
        DrawRectangleLines(left + agent.target.x * cellSize, top + agent.target.y * cellSize,
                           cellSize - gap, cellSize - gap, BLUE);

        // Interpolation: prev + (curr - prev) * alpha.
        const float x = agent.previous.x + (agent.current.x - agent.previous.x) * alpha;
        const float y = agent.previous.y + (agent.current.y - agent.previous.y) * alpha;
        DrawCircleV(centre(x, y), cellSize * 0.35f, BLUE);
    }
}

}  // namespace ff
