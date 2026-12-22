#include "render/renderer2d.hpp"

#include <algorithm>
#include <cmath>

#include "render/status_colours.hpp"

namespace ff {

Color Renderer2D::colourOf(Cell cell) const {
    switch (cell) {
        case Cell::Floor:   return theme_.floor;
        case Cell::Wall:    return theme_.wall;
        case Cell::Shelf:   return theme_.shelf;
        case Cell::DropOff: return theme_.dropOff;
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

void Renderer2D::draw(const Simulation& sim, float alpha, Rectangle area) const {
    const Map& map = sim.map();
    const MapLayout at = layout(map, area);
    const float size = static_cast<float>(at.cellSize);
    const int gap = at.cellSize > 4 ? 1 : 0;  // thin grid line between cells

    const auto drawCell = [&](GridPos p, Color colour) {
        DrawRectangle(at.left + p.x * at.cellSize, at.top + p.y * at.cellSize, at.cellSize - gap,
                      at.cellSize - gap, colour);
    };

    DrawRectangleRec(area, theme_.background);

    // 1. The map.
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            drawCell({x, y}, colourOf(map.at(x, y)));
        }
    }

    // 2. Shelves with orders on top. Picked-up orders have left the shelf, so it stays grey.
    // Waiting orders go last: in a rush a shelf can hold several, and one that nobody has
    // taken yet is the one to show. They flash: 0.3 s on, 0.3 s off.
    const bool flashOn = std::fmod(GetTime(), 0.6) < 0.3;
    for (const OrderStatus status : {OrderStatus::Assigned, OrderStatus::Waiting}) {
        const bool visible = status == OrderStatus::Assigned || flashOn;
        for (const Order& order : sim.orders()) {
            if (order.status == status) {
                drawCell(order.shelf, visible ? orderColour(status) : theme_.shelf);
            }
        }
    }

    // 3. Planned routes as small dots, under all the robots.
    const float dot = std::max(2.0f, size * 0.06f);  // smaller than 2 is hard to see
    for (const Agent& agent : sim.agents()) {
        for (std::size_t i = agent.nextStep; i < agent.path.size(); ++i) {
            const GridPos p = agent.path[i];
            DrawCircleV(at.centre(static_cast<float>(p.x), static_cast<float>(p.y)), dot, theme_.route);
        }
    }

    // 4. Robots. Interpolation: prev + (curr - prev) * alpha.
    for (const Agent& agent : sim.agents()) {
        const Vector2 middle =
            at.centre(agent.previous.x + (agent.current.x - agent.previous.x) * alpha,
                      agent.previous.y + (agent.current.y - agent.previous.y) * alpha);
        DrawCircleV(middle, size * 0.44f, theme_.robotRing);
        DrawCircleV(middle, size * 0.38f, robotColour(agent));
        if (agent.isCarrying()) {
            const float box = size * 0.3f;
            DrawRectangleV({middle.x - box / 2, middle.y - box / 2}, {box, box}, kCargoColour);
        }
        if (agent.state == AgentState::Broken) {
            const float arm = size * 0.2f;
            const float thickness = size * 0.16f;
            DrawLineEx({middle.x - arm, middle.y - arm}, {middle.x + arm, middle.y + arm},
                       thickness, kBrokenMarkColour);
            DrawLineEx({middle.x - arm, middle.y + arm}, {middle.x + arm, middle.y - arm},
                       thickness, kBrokenMarkColour);
        }
    }

    drawCounters(sim, area);
}

}  // namespace ff
