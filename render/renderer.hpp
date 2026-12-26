#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "engine/simulation.hpp"
#include "raylib.h"
#include "render/status_colours.hpp"
#include "render/theme.hpp"

namespace ff {

// Where the map is on the screen: turns cells into pixels and back.
struct MapLayout {
    int cellSize = 1;  // pixels
    int left = 0;      // top left corner of the map
    int top = 0;

    // Centre of a cell. x and y are floats so robots can sit between two cells.
    Vector2 centre(float x, float y) const {
        return {left + (x + 0.5f) * cellSize, top + (y + 0.5f) * cellSize};
    }
    // The cell under a point, or no value if the point is outside the map.
    std::optional<GridPos> cellAt(Vector2 point, const Map& map) const;
};

// Room under a map for the legend, if the map has no access zones or not. For the app's layout.
constexpr float kLegendRoom = 64;

// What the legend explains, in its order.
enum class LegendItem {
    Robot, Carrying, Blocked, Broken, OrderWaiting, RobotComing, DropOff, Charger, LowBattery,
    NoAccess
};

// Which robots show a battery bar (with batteries on). The one under the mouse always does.
enum class BatteryBars { Off, LowOrCharging, All };

// The live numbers in the top bar.
struct Counters {
    int delivered = 0;
    int waiting = 0;  // orders nobody has taken yet
    int busy = 0;     // orders a robot is on
    std::uint64_t tick = 0;
};
Counters countersOf(const Simulation& sim);

// The robot drawn under a point, or nullptr. A moving robot is drawn between two cells, so both
// count; the one that is on the cell now goes before one that just left it.
const Agent* robotUnder(const Simulation& sim, const MapLayout& layout, Vector2 point);

// Which way a robot wants to look, in degrees: where it drives, or if it waits, where it will go
// next. 0 = down the map, as the screen turns. No value: it can stay as it is.
std::optional<float> headingOf(const Agent& agent);

// Whether this robot has a battery bar now, by the setting above.
bool showsBattery(const Simulation& sim, const Agent& agent, BatteryBars bars);
// "73%" in a little box above a robot that is `size` pixels big.
void drawPercentage(Vector2 middle, float size, double level);

// What a cell, a planned route and a robot look like in the flat look.
Color cellColour(Cell cell, const Theme& theme);
void drawRouteDot(Vector2 middle, float cellSize, const Theme& theme);
void drawRobot(Vector2 middle, float cellSize, const Agent& agent, const Theme& theme);

// A lightning bolt in a box of `size` pixels round `middle`: the charging station's mark,
// yellow unless another colour is given.
void drawBolt(Vector2 middle, float size, Color colour = kChargerBolt);

// A no access cell of `map`: bold stripes like hazard tape, and a border where the zone ends, so
// cells next to each other look like one zone.
void drawNoAccess(const Map& map, GridPos cell, const MapLayout& at);

// Draws the simulation. The simulation is passed as const, so a renderer can look at it but
// can't change it. A new look is a new class with its own draw(), plus a line in
// makeRenderer(); nothing else has to change.
class Renderer {
public:
    explicit Renderer(const Theme& theme) : theme_(theme) {}
    virtual ~Renderer() = default;
    // Not copyable, because a renderer may own textures, which must be freed exactly once.
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Draws into `area` of the window. alpha is how far through the current tick we are, from
    // 0 to 1: robots are drawn that far between their previous and current cell.
    virtual void draw(const Simulation& sim, float alpha, Rectangle area) const = 0;

    // Where draw() puts the map; the app uses it to find what was clicked. The default uses
    // the biggest square cells that fit above the legend. Override it for other cell sizes.
    virtual MapLayout layout(const Map& map, Rectangle area) const;

    // A piece of warehouse that stands still, for the welcome screen: a robot is coming for the
    // order on shelf `picked`. Fills `area`: the map's height fits, and what is too wide is cut off.
    virtual void drawPicture(const Map& map, GridPos picked, const std::vector<Agent>& agents,
                             Rectangle area) const;

    // The legend by itself, for under the 3D view: how high it is in this width, and drawing it.
    float legendHeight(const Map& map, float width) const;
    void drawLegendStrip(const Map& map, Rectangle area) const;

    void setBatteryBars(BatteryBars bars) { batteryBars_ = bars; }

protected:
    // What the colours and marks mean, under the map. The same for every renderer that uses
    // the status colours.
    void drawLegend(const Map& map, Rectangle area) const;
    // One icon of it, 2r wide. Override it in a renderer that draws robots or shelves its own way.
    virtual void drawLegendIcon(LegendItem item, Vector2 middle, float r) const;

    static void drawBattery(Vector2 middle, float size, float level, bool low);

    const Theme& theme_;
    BatteryBars batteryBars_ = BatteryBars::LowOrCharging;

private:
    void drawLegendAt(const Map& map, Rectangle area, float mapLeft, float mapWidth, float top) const;
};

// Builds the renderer: the flat one in the colours of the theme, or the realistic one for a shift.
// Call it only while the window is open: renderers may load
// textures.
std::unique_ptr<Renderer> makeRenderer(ThemeKind theme, bool realistic, Shift shift);

}  // namespace ff
