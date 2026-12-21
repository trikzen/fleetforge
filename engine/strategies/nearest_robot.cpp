#include "engine/strategies/nearest_robot.hpp"

#include <algorithm>

#include "engine/strategies/route_to_shelf.hpp"

namespace ff {

std::vector<Assignment> NearestRobotStrategy::choose(const std::vector<const Order*>& waiting,
                                                     const std::vector<const Agent*>& freeRobots,
                                                     const World& world) const {
    for (const Order* order : waiting) {
        const auto distance = [&](const Agent* robot) {
            return world.scenario.estimateSteps(robot->current, order->shelf);
        };
        // Closest first. A stable sort leaves ties in the order they were in, so the lower id
        // goes first and runs replay exactly.
        std::vector<const Agent*> closest = freeRobots;
        std::stable_sort(closest.begin(), closest.end(), [&](const Agent* a, const Agent* b) {
            return distance(a) < distance(b);
        });
        // Usually the first one. But the distance is only a guess: there may be no way there.
        for (const Agent* robot : closest) {
            if (!routeToShelf(*robot, *order, world).empty()) {
                return {{order->id, robot->id, static_cast<double>(distance(robot)), {}}};
            }
        }
    }
    return {};  // no free robot can get to any of these shelves
}

}  // namespace ff
