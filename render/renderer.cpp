#include "render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "render/renderer2d.hpp"

namespace ff {

namespace {

constexpr int kMargin = 20;  // empty space around the map, in pixels
constexpr int kTopBar = 64;  // room above the map for two lines of text
constexpr int kFontSize = 20;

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
    const int width = static_cast<int>(area.width);
    const int height = static_cast<int>(area.height);
    MapLayout result;
    result.cellSize = std::max(1, std::min((width - 2 * kMargin) / map.width(),
                                           (height - 2 * kMargin - kTopBar) / map.height()));
    result.left = static_cast<int>(area.x) + (width - result.cellSize * map.width()) / 2;
    result.top = static_cast<int>(area.y) + kTopBar +
                 (height - kTopBar - result.cellSize * map.height()) / 2;
    return result;
}

void Renderer::drawCounters(const Simulation& sim, Rectangle area) const {
    int waiting = 0;
    for (const Order& order : sim.orders()) {
        waiting += order.status == OrderStatus::Waiting ? 1 : 0;
    }
    const std::string counters = "Delivered " + std::to_string(sim.ordersDelivered()) +
                                 "   Waiting " + std::to_string(waiting) +
                                 "   Busy " + std::to_string(sim.orders().size() - waiting) +
                                 "   Tick " + std::to_string(sim.tick());
    const bool cooperative = sim.pathfinding() == PathfindingKind::Cooperative;
    const std::string methods = "Strategy: " + sim.strategy().name() + "   Pathfinding: " +
                                (cooperative ? "cooperative A*" : "plain A*");
    const int left = static_cast<int>(area.x) + kMargin;
    const int top = static_cast<int>(area.y);
    DrawText(counters.c_str(), left, top + 10, kFontSize, theme_.text);
    DrawText(methods.c_str(), left, top + 36, kFontSize, theme_.accentText);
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
