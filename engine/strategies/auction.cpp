#include "engine/strategies/auction.hpp"

#include "engine/strategies/route_to_shelf.hpp"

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
    const std::vector<GridPos> route = routeToShelf(robot, order, world);
    if (route.empty()) {
        return std::nullopt;  // can't get there: no bid
    }
    return bidForRoute(robot, route, world);
}

double AuctionStrategy::bidForRoute(const Agent& robot, const std::vector<GridPos>& route,
                                    const World& world) const {
    // Congestion: every robot in the way is likely to cost a wait or a detour.
    int robotsMet = 0;
    for (std::size_t i = 1; i < route.size(); ++i) {  // route[0] is where the bidder stands
        robotsMet += robotsUsing(route[i], robot, world);
    }
    return world.scenario.routeCost(route) + congestionPenalty_ * robotsMet;
}

std::vector<Assignment> AuctionStrategy::choose(const std::vector<const Order*>& waiting,
                                                const std::vector<const Agent*>& freeRobots,
                                                const World& world) const {
    for (const Order* order : waiting) {
        Assignment result;
        for (const Agent* robot : freeRobots) {
            const std::optional<double> bid = computeBid(*robot, *order, world);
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
