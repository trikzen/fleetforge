#pragma once

#include <memory>
#include <optional>

#include "engine/simulation.hpp"
#include "raylib.h"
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
    // the biggest square cells that fit, below the counters. Override it for other cell sizes.
    virtual MapLayout layout(const Map& map, Rectangle area) const;

protected:
    // The two text lines above the map, the same for every renderer.
    void drawCounters(const Simulation& sim, Rectangle area) const;

    const Theme& theme_;
};

// Builds the renderer for a theme. Call it only while the window is open: renderers may load
// textures.
std::unique_ptr<Renderer> makeRenderer(ThemeKind kind);

}  // namespace ff
