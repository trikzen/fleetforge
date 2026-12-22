#include "engine/strategies/route_to_shelf.hpp"

#include <algorithm>

#include "engine/pathfinding.hpp"

namespace ff {

std::vector<GridPos> routeToShelf(const Agent& robot, const Order& order, const World& world) {
    const std::vector<GridPos> broken = brokenRobotCells(world.robots);
    return findPathToNearest(
        world.map, world.scenario, robot.current,
        [&](GridPos p) { return world.scenario.isPickupSpot(world.map, order.shelf, p); },
        [&](GridPos p) { return std::find(broken.begin(), broken.end(), p) != broken.end(); });
}

}  // namespace ff
