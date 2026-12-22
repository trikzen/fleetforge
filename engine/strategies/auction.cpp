#include "engine/strategies/auction.hpp"

#include <algorithm>

#include "engine/pathfinding.hpp"

namespace ff {

namespace {

// How many other robots stand on this cell, or plan to drive through it.
int robotsUsing(GridPos cell, const Agent& bidder, const World& world) {
    int count = 0;
    for (const Agent& other : world.robots) {
        if (other.id == bidder.id) {
            continue;
        }
        bool uses = other.current == cell;
        for (std::size_t i = other.nextStep; !uses && i < other.path.size(); ++i) {
            uses = other.path[i] == cell;
        }
        count += uses ? 1 : 0;
    }
    return count;
}

}  // namespace

std::optional<double> AuctionStrategy::computeBid(const Agent& robot, const Order& order,
                                                  const World& world) const {
    // The real route to the shelf, going round shelves and walls, where the nearest-robot
    // strategy only guesses the distance.
    const GridPos shelf = order.shelf;
    const std::vector<GridPos> broken = brokenRobotCells(world.robots);
    const std::vector<GridPos> route = findPathToNearest(
        world.map, world.scenario, robot.current,
        [&](GridPos p) { return world.scenario.isPickupSpot(world.map, shelf, p); },
        [&](GridPos p) { return std::find(broken.begin(), broken.end(), p) != broken.end(); });
    if (route.empty()) {
        return std::nullopt;  // can't get there: no bid
    }

    // Congestion: every robot in the way is likely to cost a wait or a detour.
    int robotsMet = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {  // route[0] is where the bidder stands
        robotsMet += robotsUsing(route[i], robot, world);
    }
    return world.scenario.routeCost(route) + congestionPenalty_ * robotsMet;
}

Assignment AuctionStrategy::choose(const Order& order, const std::vector<const Agent*>& freeRobots,
                                   const World& world) const {
    Assignment result;
    for (const Agent* robot : freeRobots) {
        const std::optional<double> bid = computeBid(*robot, order, world);
        if (!bid) {
            continue;
        }
        result.bids.push_back({robot->id, *bid});
        // Strictly less: on a tie the lower id wins, so runs replay exactly.
        if (result.agentId == -1 || *bid < result.cost) {
            result.agentId = robot->id;
            result.cost = *bid;
        }
    }
    return result;
}

}  // namespace ff
