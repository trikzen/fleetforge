#include "engine/strategies/auction.hpp"

#include <algorithm>
#include <cstddef>

#include "engine/strategies/route_to_shelf.hpp"

namespace ff {

namespace {

// Does this robot stand on the cell, or plan to drive through it?
bool uses(const Agent& robot, GridPos cell) {
    return robot.current == cell ||
           (robot.nextStep < robot.path.size() &&
            std::find(robot.path.begin() + static_cast<std::ptrdiff_t>(robot.nextStep),
                      robot.path.end(), cell) != robot.path.end());
}

}  // namespace

RouteTraffic::RouteTraffic(const World& world)
    : width_(world.map.width()),
      robotsOn_(static_cast<std::size_t>(world.map.width() * world.map.height()), 0) {
    // A route can cross the same cell twice, but the robot counts only once there. So this
    // remembers which robot was counted last on each cell.
    std::vector<const Agent*> lastCounted(robotsOn_.size(), nullptr);
    for (const Agent& robot : world.robots) {
        const auto count = [&](GridPos cell) {
            const auto index = static_cast<std::size_t>(cell.y * width_ + cell.x);
            if (lastCounted[index] != &robot) {
                lastCounted[index] = &robot;
                ++robotsOn_[index];
            }
        };
        count(robot.current);
        for (std::size_t i = robot.nextStep; i < robot.path.size(); ++i) {
            count(robot.path[i]);
        }
    }
}

int RouteTraffic::othersOn(GridPos cell, const Agent& bidder) const {
    return robotsOn_[static_cast<std::size_t>(cell.y * width_ + cell.x)] -
           (uses(bidder, cell) ? 1 : 0);
}

std::optional<double> AuctionStrategy::computeBid(const Agent& robot, const Order& order,
                                                  const World& world) const {
    return computeBid(robot, order, world, RouteTraffic(world));
}

std::optional<double> AuctionStrategy::computeBid(const Agent& robot, const Order& order,
                                                  const World& world,
                                                  const RouteTraffic& traffic) const {
    // The real route to the shelf, going round shelves and walls, where the nearest-robot
    // strategy only guesses the distance.
    const std::vector<GridPos> route = routeToShelf(robot, order, world);
    if (route.empty()) {
        return std::nullopt;  // can't get there: no bid
    }
    return bidForRoute(robot, route, world, traffic);
}

double AuctionStrategy::bidForRoute(const Agent& robot, const std::vector<GridPos>& route,
                                    const World& world, const RouteTraffic& traffic) const {
    // Congestion: every robot in the way is likely to cost a wait or a detour.
    int robotsMet = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {  // route[0] is where the bidder stands
        robotsMet += traffic.othersOn(route[i], robot);
    }
    return world.scenario.routeCost(route) + congestionPenalty_ * robotsMet;
}

std::vector<Assignment> AuctionStrategy::choose(const std::vector<const Order*>& waiting,
                                                const std::vector<const Agent*>& freeRobots,
                                                const World& world) const {
    const RouteTraffic traffic(world);
    for (const Order* order : waiting) {
        Assignment result;
        for (const Agent* robot : freeRobots) {
            const std::optional<double> bid = computeBid(*robot, *order, world, traffic);
            if (!bid) {
                continue;
            }
            result.bids.push_back({robot->id, *bid});
            // Strictly less: on a tie the lower id wins, so runs replay exactly.
            if (result.agentId == -1 || *bid < result.cost) {
                result.orderId = order->id;
                result.agentId = robot->id;
                result.cost = *bid;
            }
        }
        if (result.agentId != -1) {
            return {result};
        }
    }
    return {};  // no free robot can get to any of these shelves
}

}  // namespace ff
