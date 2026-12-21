#include "engine/strategies/nearest_robot.hpp"

namespace ff {

Assignment NearestRobotStrategy::choose(const Order& order,
                                        const std::vector<const Agent*>& freeRobots,
                                        const World& world) const {
    Assignment best;
    for (const Agent* robot : freeRobots) {
        const double distance = world.scenario.estimateSteps(robot->current, order.shelf);
        // Strictly less: on a tie the earlier robot (lower id) keeps it, so runs replay exactly.
        if (best.agentId == -1 || distance < best.cost) {
            best.agentId = robot->id;
            best.cost = distance;
        }
    }
    return best;
}

}  // namespace ff
