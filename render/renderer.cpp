#include "render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "render/renderer2d.hpp"
#include "render/status_colours.hpp"
#include "render/text.hpp"
#include "render/warehouse_renderer.hpp"

namespace ff {

namespace {

constexpr int kMargin = 14;        // empty space round the map, in pixels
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

constexpr const char* kLegendNames[] = {"Robot",         "Carrying",     "Blocked",  "Broken",
                                        "Order waiting", "Robot coming", "Drop-off", "Charger",
                                        "Low battery",   "No access"};
constexpr int kLegendColumns = 5;   // at most
constexpr float kLegendGap = 14;    // between two columns, at least
constexpr float kLegendText = kLegendIcon + 12;  // from the start of an icon to its name

int legendCount(const Map& map) { return hasNoAccess(map) ? 10 : 9; }

// How wide column `column` is if the legend has `columns` of them: its longest name decides.
float legendColumnWidth(int count, int columns, int column) {
    float width = 0;
    for (int i = column; i < count; i += columns) {
        width = std::max(width, kLegendText + measureText(kLegendNames[i], TextStyle::Body).x);
    }
    return width;
}

float legendWidth(int count, int columns) {
    float width = kLegendGap * static_cast<float>(columns - 1);
    for (int column = 0; column < columns; ++column) {
        width += legendColumnWidth(count, columns, column);
    }
    return width;
}

// Five columns, or fewer in a narrow place (with the browser zoomed in, the panel takes much room).
int legendColumns(int count, float room) {
    int columns = kLegendColumns;
    while (columns > 1 && legendWidth(count, columns) > room) {
        --columns;
    }
    return columns;
}

int legendRows(const Map& map, float room) {
    const int columns = legendColumns(legendCount(map), room);
    return (legendCount(map) + columns - 1) / columns;  // rounded up
}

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

// Which way a robot wants to look, in degrees: where it drives, or if it waits, where it will go
// next. 0 = down the map; the screen's y points down too. No value: it can stay as it is.
std::optional<float> headingOf(const Agent& agent) {
    const GridPos from = agent.previous;
    GridPos to = agent.current;
    if (from == to && agent.nextStep < agent.path.size()) {
        to = agent.path[agent.nextStep];
    }
    if (from == to) {
        return std::nullopt;
    }
    return -std::atan2(static_cast<float>(to.x - from.x), static_cast<float>(to.y - from.y)) * RAD2DEG;
}

MapLayout Renderer::layout(const Map& map, Rectangle area) const {
    const int width = static_cast<int>(area.width) - 2 * kMargin;
    const int height = static_cast<int>(area.height) - 2 * kMargin - 12 -
                       kLegendRow * legendRows(map, static_cast<float>(width));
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
    // Robots, not orders: with batching one robot can have several.
    for (const Agent& robot : sim.agents()) {
        counters.busy += robot.orderId != -1 ? 1 : 0;
    }
    counters.delivered = sim.ordersDelivered();
    counters.tick = sim.tick();
    return counters;
}

void Renderer::drawLegend(const Map& map, Rectangle area) const {
    const MapLayout at = layout(map, area);
    drawLegendAt(map, area, static_cast<float>(at.left), static_cast<float>(at.cellSize * map.width()),
                 static_cast<float>(at.top + at.cellSize * map.height() + 14));
}

float Renderer::legendHeight(const Map& map, float width) const {
    return static_cast<float>(kLegendRow * legendRows(map, width - 2 * kMargin)) + 14;
}

void Renderer::drawLegendStrip(const Map& map, Rectangle area) const {
    DrawRectangleRec(area, theme_.background);
    drawLegendAt(map, area, area.x + kMargin, area.width - 2 * kMargin, area.y + 11);
}

// Rows of five or less: an icon drawn the way the map draws it, and its name.
void Renderer::drawLegendAt(const Map& map, Rectangle area, float mapLeft, float mapWidth,
                            float top) const {
    const float r = kLegendIcon / 2.0f;
    const int count = legendCount(map);
    const float room = area.width - 2 * kMargin;
    const int columns = legendColumns(count, room);

    // Spread over the width of the map, or next to each other if the map is narrower than the
    // words; then it may stick out on both sides, but stays inside the area.
    const float needed = legendWidth(count, columns);
    const float spread = std::max(0.0f, mapWidth - needed) / static_cast<float>(columns);
    const float middle = mapLeft + mapWidth / 2;
    float left = needed < mapWidth ? mapLeft : middle - needed / 2;
    left = std::clamp(left, area.x + kMargin, area.x + kMargin + std::max(0.0f, room - needed));
    float starts[kLegendColumns] = {};
    for (int column = 0; column < columns; ++column) {
        starts[column] = left;
        left += legendColumnWidth(count, columns, column) + kLegendGap + spread;
    }

    for (int i = 0; i < count; ++i) {
        const float x = starts[i % columns];
        const float y = top + kLegendRow * static_cast<float>(i / columns);
        const Vector2 c{x + r + 2, y + r + 1};  // middle of the icon
        drawLegendIcon(static_cast<LegendItem>(i), c, r);
        drawText(kLegendNames[i], {x + kLegendText, y - 1}, TextStyle::Body, theme_.textMuted);
    }
}

void Renderer::drawLegendIcon(LegendItem item, Vector2 c, float r) const {
    const Rectangle box{c.x - r, c.y - r, 2 * r, 2 * r};
    switch (item) {
        case LegendItem::Robot: DrawCircleV(c, r, kRobotColour); break;
        case LegendItem::Carrying:
            DrawCircleV(c, r, kRobotColour);
            DrawRectangleV({c.x - r * 0.4f, c.y - r * 0.4f}, {r * 0.8f, r * 0.8f}, kCargoColour);
            break;
        case LegendItem::Blocked: DrawCircleV(c, r, kBlockedColour); break;
        case LegendItem::Broken: DrawCircleV(c, r, kBrokenColour); break;
        case LegendItem::OrderWaiting: DrawRectangleRec(box, orderColour(OrderStatus::Waiting)); break;
        case LegendItem::RobotComing: DrawRectangleRec(box, orderColour(OrderStatus::Assigned)); break;
        case LegendItem::DropOff: DrawRectangleRec(box, theme_.dropOff); break;
        case LegendItem::Charger:
            DrawRectangleRounded(box, 0.25f, 4, theme_.charger);
            drawBolt(c, 2 * r);
            break;
        case LegendItem::LowBattery:
            DrawRectangleRec({c.x - r * 1.3f, c.y - r * 0.5f, r * 2.6f, r}, kBatteryCase);
            DrawRectangleRec({c.x - r * 1.3f + 1, c.y - r * 0.5f + 1, r * 0.8f, r - 2}, kBatteryLow);
            break;
        case LegendItem::NoAccess: {
            Map sample(1, 1);
            sample.set(0, 0, Cell::NoAccess);
            drawNoAccess(sample, {0, 0},
                         {static_cast<int>(2 * r), static_cast<int>(c.x - r), static_cast<int>(c.y - r)});
            break;
        }
    }
}

bool showsBattery(const Simulation& sim, const Agent& agent, BatteryBars bars) {
    // By default only when it matters, to keep the map calm.
    const bool matters = agent.state == AgentState::Charging || sim.batteryLow(agent);
    return sim.batteryOn() && (bars == BatteryBars::All ||
                               (bars == BatteryBars::LowOrCharging && matters));
}

// A small bar across the top of a robot: red when it is low, green otherwise.
void Renderer::drawBattery(Vector2 middle, float size, float level, bool low) {
    const float width = size * 0.8f;
    const float height = std::max(5.0f, size * 0.24f);
    const Rectangle box{middle.x - width / 2, middle.y - size * 0.5f, width, height};
    DrawRectangleRec(box, kBatteryCase);
    DrawRectangleRec({box.x + 1, box.y + 1, (width - 2) * level, height - 2},
                     low ? kBatteryLow : kBatteryOk);
}

// "73%" in a little box above a robot.
void drawPercentage(Vector2 middle, float size, double level) {
    constexpr float kPad = 4;
    const std::string text = std::to_string(static_cast<int>(std::lround(level * 100))) + "%";
    const Vector2 textSize = measureText(text, TextStyle::Strong);
    const Rectangle box{middle.x - textSize.x / 2 - kPad,
                        middle.y - size * 0.5f - textSize.y - 2 * kPad - 2, textSize.x + 2 * kPad,
                        textSize.y + 2 * kPad};
    DrawRectangleRounded(box, 0.3f, 4, kBatteryCase);
    drawText(text, {box.x + kPad, box.y + kPad}, TextStyle::Strong, WHITE);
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

// The flat look: squares and circles in the colours of the theme.
void Renderer::drawPicture(const Map& map, GridPos picked, const std::vector<Agent>& agents,
                           Rectangle area) const {
    const float size = area.height / static_cast<float>(map.height());
    DrawRectangleRec(area, theme_.background);
    const auto drawCell = [&](GridPos p, Color colour) {
        const Rectangle cell{area.x + static_cast<float>(p.x) * size,
                             area.y + static_cast<float>(p.y) * size, size - 1, size - 1};
        DrawRectangleRec(GetCollisionRec(cell, area), colour);  // the last column is cut off
    };
    const auto centre = [&](GridPos p) {
        return Vector2{area.x + (static_cast<float>(p.x) + 0.5f) * size,
                       area.y + (static_cast<float>(p.y) + 0.5f) * size};
    };
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            drawCell({x, y}, cellColour(map.at(x, y), theme_));
        }
    }
    drawCell(picked, orderColour(OrderStatus::Assigned));
    for (const Agent& agent : agents) {
        for (std::size_t i = agent.nextStep; i < agent.path.size(); ++i) {
            drawRouteDot(centre(agent.path[i]), size, theme_);
        }
    }
    for (const Agent& agent : agents) {
        drawRobot(centre(agent.current), size, agent, theme_);
    }
}

std::unique_ptr<Renderer> makeRenderer(ThemeKind theme, bool realistic, Shift shift) {
    if (realistic) {
        return std::make_unique<WarehouseRenderer>(mapThemeFor(shift), warehouseLookFor(shift));
    }
    return std::make_unique<Renderer2D>(themeFor(theme));
}

}  // namespace ff
