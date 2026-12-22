#include "render/renderer2d.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "render/status_colours.hpp"

namespace ff {

Color Renderer2D::colourOf(Cell cell) const {
    switch (cell) {
        case Cell::Floor:   return theme_.floor;
        case Cell::Wall:    return theme_.wall;
        case Cell::Shelf:   return theme_.shelf;
        case Cell::DropOff: return theme_.dropOff;
        case Cell::Charger: return theme_.charger;
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

// A lightning bolt, as two triangles. raylib wants the corners counterclockwise.
void Renderer2D::drawBolt(Vector2 middle, float size) {
    const auto at = [&](float x, float y) {
        return Vector2{middle.x + x * size, middle.y + y * size};
    };
    DrawTriangle(at(0.12f, -0.36f), at(-0.22f, 0.06f), at(0.06f, 0.06f), kChargerBolt);
    DrawTriangle(at(-0.06f, -0.06f), at(-0.12f, 0.36f), at(0.22f, -0.06f), kChargerBolt);
}

// A small bar across the top of a robot: red when it is low, green otherwise.
void Renderer2D::drawBattery(Vector2 middle, float size, float level, bool low) {
    const float width = size * 0.8f;
    const float height = std::max(5.0f, size * 0.24f);
    const Rectangle box{middle.x - width / 2, middle.y - size * 0.5f, width, height};
    DrawRectangleRec(box, kBatteryCase);
    DrawRectangleRec({box.x + 1, box.y + 1, (width - 2) * level, height - 2},
                     low ? kBatteryLow : kBatteryOk);
}

// "73%" in a little box above a robot.
void Renderer2D::drawPercentage(Vector2 middle, float size, double level) const {
    constexpr int kFont = 20;
    constexpr int kPad = 4;
    const std::string text = std::to_string(static_cast<int>(std::lround(level * 100))) + "%";
    const int width = MeasureText(text.c_str(), kFont) + 2 * kPad;
    const int x = static_cast<int>(middle.x) - width / 2;
    const int y = static_cast<int>(middle.y - size * 0.5f) - kFont - 2 * kPad - 2;
    DrawRectangle(x, y, width, kFont + 2 * kPad, kBatteryCase);
    DrawText(text.c_str(), x + kPad, y + kPad, kFont, theme_.text);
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
            // Without batteries there are no charging stations: just the wall they are set in.
            const bool charger = map.at(x, y) == Cell::Charger;
            Color colour = colourOf(charger && !sim.batteryOn() ? Cell::Wall : map.at(x, y));
            // Popular shelves are darker, in proportion to their share of the orders: the top one
            // gets the most, and with skew 1 the second gets half as much (see popular_shelves.cpp).
            if (map.at(x, y) == Cell::Shelf && sim.popularShelvesOn()) {
                const int rank = sim.popularityRank({x, y});
                const double share = 1.0 / std::pow(static_cast<double>(rank), sim.shelfSkew());
                colour = ColorBrightness(colour, static_cast<float>(-0.6 * share));
            }
            drawCell({x, y}, colour);
            if (charger && sim.batteryOn()) {
                drawBolt(at.centre(static_cast<float>(x), static_cast<float>(y)), size);
            }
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
    // The one under the mouse also shows its battery, so you can see it before it runs low.
    const Agent* hovered = sim.batteryOn() ? robotUnder(sim, at, GetMousePosition()) : nullptr;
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
        const bool charging = agent.state == AgentState::Charging;
        // By default only when it matters, to keep the map calm.
        const bool matters = charging || sim.batteryLow(agent);
        const bool showBar = batteryBars_ == BatteryBars::All ||
                             (batteryBars_ == BatteryBars::LowOrCharging && matters);
        if (sim.batteryOn() && (showBar || &agent == hovered)) {
            const bool low = sim.batteryLow(agent) && !charging;
            drawBattery(middle, size, static_cast<float>(sim.batteryLevel(agent)), low);
        }
    }
    if (hovered != nullptr) {  // last, so no other robot is drawn over it
        const Vector2 middle =
            at.centre(hovered->previous.x + (hovered->current.x - hovered->previous.x) * alpha,
                      hovered->previous.y + (hovered->current.y - hovered->previous.y) * alpha);
        drawPercentage(middle, size, sim.batteryLevel(*hovered));
    }

    drawCounters(sim, area);
}

}  // namespace ff
