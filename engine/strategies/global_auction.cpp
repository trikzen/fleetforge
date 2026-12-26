#include "engine/strategies/global_auction.hpp"

#include <algorithm>
#include <optional>

#include "engine/min_cost_matching.hpp"
#include "engine/pathfinding.hpp"

namespace ff {

std::vector<Assignment> GlobalAuctionStrategy::choose(const std::vector<const Order*>& waiting,
                                                      const std::vector<const Agent*>& freeRobots,
                                                      const World& world) const {
    // Far more than any real route costs, so a pair that can't work is only made when there is
    // nothing better, and then thrown away below.
    constexpr double kImpossible = 1e9;

    // Every robot works out its routes once, instead of once per order.
    const std::vector<GridPos> broken = brokenRobotCells(world.robots);
    const auto isBroken = [&](GridPos p) {
        return std::find(broken.begin(), broken.end(), p) != broken.end();
    };
    std::vector<RoutesFrom> routesOf;
    for (const Agent* robot : freeRobots) {
        routesOf.emplace_back(world.map, world.scenario, robot->current, isBroken);
    }

    const RouteTraffic traffic(world);

    // One row per order, one column per robot.
    std::vector<std::vector<std::optional<double>>> bids;
    std::vector<std::vector<double>> costs;
    for (const Order* order : waiting) {
        const double bonus =
            waitingBonus_ * static_cast<double>(world.tick - order->createdTick);
        const std::vector<GridPos> spots = pickupSpots(world.map, world.scenario, order->shelf);
        auto& bidRow = bids.emplace_back();
        auto& costRow = costs.emplace_back();
        for (std::size_t r = 0; r < freeRobots.size(); ++r) {
            const std::vector<GridPos> route = routesOf[r].toNearest(spots);
            std::optional<double> bid;  // no bid if the robot can't get there
            if (!route.empty()) {
                bid = auction_.bidForRoute(*freeRobots[r], route, world, traffic);
            }
            bidRow.push_back(bid);
            costRow.push_back(bid ? *bid - bonus : kImpossible);
        }
    }

    const std::vector<int> robotFor = minCostMatching(costs);
    std::vector<Assignment> result;
    for (std::size_t i = 0; i < waiting.size(); ++i) {
        if (robotFor[i] < 0 || !bids[i][static_cast<std::size_t>(robotFor[i])]) {
            continue;  // no robot left for this order, or none that can get there
        }
        const auto winner = static_cast<std::size_t>(robotFor[i]);
        Assignment assignment;
        assignment.orderId = waiting[i]->id;
        assignment.agentId = freeRobots[winner]->id;
        assignment.cost = *bids[i][winner];
        // Only the bids on orders that were handed out. The others bid again next tick, and
        // with 100 orders waiting that would flood the event log.
        for (std::size_t r = 0; r < freeRobots.size(); ++r) {
            if (bids[i][r]) {
                assignment.bids.push_back({freeRobots[r]->id, *bids[i][r]});
            }
        }
        result.push_back(assignment);
    }
    return result;
}

}  // namespace ff
