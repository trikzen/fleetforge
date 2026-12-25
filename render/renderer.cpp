#include "render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "render/renderer2d.hpp"
#include "render/status_colours.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr int kMargin = 24;        // empty space round the map, in pixels
constexpr int kLegendRow = 26;
constexpr int kLegendIcon = 16;

bool hasNoAccess(const Map& map) {
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) == Cell::NoAccess) {
                return true;
            }
        }
    }
    return false;
}

// Room under the map for the legend: two rows, and a third if the map has no access zones.
int legendHeight(const Map& map) { return 12 + kLegendRow * (hasNoAccess(map) ? 3 : 2); }

}  // namespace

std::optional<GridPos> MapLayout::cellAt(Vector2 point, const Map& map) const {
    // floor, not a plain cast: a cast rounds -0.5 to 0, which would count as the first cell.
    const int x = static_cast<int>(std::floor((point.x - left) / cellSize));
    const int y = static_cast<int>(std::floor((point.y - top) / cellSize));
    if (!map.contains(x, y)) {
        return std::nullopt;
    }
    return GridPos{x, y};
}

const Agent* robotUnder(const Simulation& sim, const MapLayout& layout, Vector2 point) {
    const std::optional<GridPos> cell = layout.cellAt(point, sim.map());
    if (!cell) {
        return nullptr;
    }
    const Agent* found = nullptr;
    for (const Agent& agent : sim.agents()) {
        if (agent.current == *cell || (found == nullptr && agent.previous == *cell)) {
            found = &agent;
        }
    }
    return found;
}

MapLayout Renderer::layout(const Map& map, Rectangle area) const {
    const int width = static_cast<int>(area.width) - 2 * kMargin;
    const int height = static_cast<int>(area.height) - 2 * kMargin - legendHeight(map);
    MapLayout result;
    result.cellSize = std::max(1, std::min(width / map.width(), height / map.height()));
    result.left = static_cast<int>(area.x) + kMargin + (width - result.cellSize * map.width()) / 2;
    result.top = static_cast<int>(area.y) + kMargin;
    return result;
}

Counters countersOf(const Simulation& sim) {
    Counters counters;
    for (const Order& order : sim.orders()) {
        counters.waiting += order.status == OrderStatus::Waiting ? 1 : 0;
    }
    counters.busy = static_cast<int>(sim.orders().size()) - counters.waiting;
    counters.delivered = sim.ordersDelivered();
    counters.tick = sim.tick();
    return counters;
}

// Rows of four, under the map: an icon drawn the way the map draws it, and its name.
void Renderer::drawLegend(const Map& map, Rectangle area) const {
    const MapLayout at = layout(map, area);
    const float left = static_cast<float>(at.left);
    const float top = static_cast<float>(at.top + at.cellSize * map.height() + 14);
    const float column = static_cast<float>(at.cellSize * map.width()) / 4;
    const float r = kLegendIcon / 2.0f;

    const char* names[] = {"Robot",         "Carrying",     "Blocked", "Broken",
                           "Order waiting", "Robot coming", "Charger", "Low battery",
                           "No access"};
    const int count = hasNoAccess(map) ? 9 : 8;
    for (int i = 0; i < count; ++i) {
        const float x = left + column * static_cast<float>(i % 4);
        const float y = top + kLegendRow * static_cast<float>(i / 4);
        const Vector2 c{x + r + 2, y + r + 1};  // middle of the icon
        switch (i) {
            case 0: DrawCircleV(c, r, kRobotColour); break;
            case 1:
                DrawCircleV(c, r, kRobotColour);
                DrawRectangleV({c.x - r * 0.4f, c.y - r * 0.4f}, {r * 0.8f, r * 0.8f}, kCargoColour);
                break;
            case 2: DrawCircleV(c, r, kBlockedColour); break;
            case 3: DrawCircleV(c, r, kBrokenColour); break;
            case 4: DrawRectangleV({c.x - r, c.y - r}, {2 * r, 2 * r}, orderColour(OrderStatus::Waiting)); break;
            case 5: DrawRectangleV({c.x - r, c.y - r}, {2 * r, 2 * r}, orderColour(OrderStatus::Assigned)); break;
            case 6:
                DrawRectangleRounded({c.x - r, c.y - r, 2 * r, 2 * r}, 0.25f, 4, theme_.charger);
                drawBolt(c, 2 * r);
                break;
            case 8: {
                Map sample(1, 1);
                sample.set(0, 0, Cell::NoAccess);
                drawNoAccess(sample, {0, 0},
                             {kLegendIcon, static_cast<int>(c.x - r), static_cast<int>(c.y - r)});
                break;
            }
            default:
                DrawRectangleRec({c.x - r * 1.3f, c.y - r * 0.5f, r * 2.6f, r}, kBatteryCase);
                DrawRectangleRec({c.x - r * 1.3f + 1, c.y - r * 0.5f + 1, r * 0.8f, r - 2},
                                 kBatteryLow);
                break;
        }
        drawText(names[i], {x + 2 * r + 12, y - 1}, TextStyle::Body, theme_.textMuted);
    }
}

Color cellColour(Cell cell, const Theme& theme) {
    switch (cell) {
        case Cell::Floor:   return theme.floor;
        case Cell::Wall:    return theme.wall;
        case Cell::Shelf:   return theme.shelf;
        case Cell::DropOff: return theme.dropOff;
        case Cell::Charger: return theme.charger;
        case Cell::NoAccess: return kNoAccessBase;  // under its stripes
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

void drawRouteDot(Vector2 middle, float cellSize, const Theme& theme) {
    DrawCircleV(middle, std::max(2.0f, cellSize * 0.06f), theme.route);  // smaller is hard to see
}

void drawRobot(Vector2 middle, float cellSize, const Agent& agent, const Theme& theme) {
    DrawCircleV(middle, cellSize * 0.44f, theme.robotRing);
    DrawCircleV(middle, cellSize * 0.38f, robotColour(agent));
    if (agent.isCarrying()) {
        const float box = cellSize * 0.3f;
        DrawRectangleV({middle.x - box / 2, middle.y - box / 2}, {box, box}, kCargoColour);
    }
    if (agent.state == AgentState::Broken) {
        const float arm = cellSize * 0.2f;
        const float thickness = cellSize * 0.16f;
        DrawLineEx({middle.x - arm, middle.y - arm}, {middle.x + arm, middle.y + arm}, thickness,
                   kBrokenMarkColour);
        DrawLineEx({middle.x - arm, middle.y + arm}, {middle.x + arm, middle.y - arm}, thickness,
                   kBrokenMarkColour);
    }
}

// A lightning bolt, as two triangles. raylib wants the corners counterclockwise.
void drawBolt(Vector2 middle, float size, Color colour) {
    const auto at = [&](float x, float y) {
        return Vector2{middle.x + x * size, middle.y + y * size};
    };
    DrawTriangle(at(0.12f, -0.36f), at(-0.22f, 0.06f), at(0.06f, 0.06f), colour);
    DrawTriangle(at(-0.06f, -0.06f), at(-0.12f, 0.36f), at(0.22f, -0.06f), colour);
}

void drawNoAccess(const Map& map, GridPos cell, const MapLayout& at) {
    const float s = static_cast<float>(at.cellSize);
    const float left = static_cast<float>(at.left + cell.x * at.cellSize);
    const float top = static_cast<float>(at.top + cell.y * at.cellSize);
    const auto point = [&](float x, float y) { return Vector2{left + x * s, top + y * s}; };

    // Stripes half a cell wide, from the top left to the bottom right: a wide one through the
    // middle and a corner. The pattern repeats every cell, so it runs on into the next one.
    DrawRectangleRec({left, top, s, s}, kNoAccessBase);
    DrawTriangle(point(0, 0), point(1, 1), point(1, 0.5f), kNoAccessStripe);
    DrawTriangle(point(0, 0), point(1, 0.5f), point(0.5f, 0), kNoAccessStripe);
    DrawTriangle(point(0, 0.5f), point(0, 1), point(0.5f, 1), kNoAccessStripe);

    const auto endsAt = [&](int x, int y) {
        return !map.contains(x, y) || map.at(x, y) != Cell::NoAccess;
    };
    const float edge = std::max(1.0f, std::round(s * 0.09f));
    if (endsAt(cell.x, cell.y - 1)) DrawRectangleRec({left, top, s, edge}, kNoAccessStripe);
    if (endsAt(cell.x, cell.y + 1)) DrawRectangleRec({left, top + s - edge, s, edge}, kNoAccessStripe);
    if (endsAt(cell.x - 1, cell.y)) DrawRectangleRec({left, top, edge, s}, kNoAccessStripe);
    if (endsAt(cell.x + 1, cell.y)) DrawRectangleRec({left + s - edge, top, edge, s}, kNoAccessStripe);
}

std::unique_ptr<Renderer> makeRenderer(ThemeKind kind) {
    // Light and dark are the same flat drawing in different colours. A theme that draws
    // differently (pixel art) gets its own class and its own case here.
    switch (kind) {
        case ThemeKind::Light:
        case ThemeKind::Dark: return std::make_unique<Renderer2D>(themeFor(kind));
    }
    return std::make_unique<Renderer2D>(themeFor(kind));  // can't happen; keeps the compiler happy
}

}  // namespace ff
