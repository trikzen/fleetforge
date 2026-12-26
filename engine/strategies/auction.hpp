#pragma once

#include <optional>
#include <vector>

#include "engine/strategy.hpp"

namespace ff {

// How many robots stand on each cell, or plan to drive through it. Counted once, and then looked up
// for every cell of every route: much faster than going through all robots each time.
class RouteTraffic {
public:
    explicit RouteTraffic(const World& world);

    // The bidder itself doesn't count. It has to be one of the world's robots.
    int othersOn(GridPos cell, const Agent& bidder) const;

private:
    int width_;
    std::vector<int> robotsOn_;  // index = cell
};

// First-price sealed-bid auction, one order at a time, oldest first: every free robot works out what the order would really cost
// it and bids that; the lowest bid wins. All the intelligence is in computeBid, so smarter
// costs later (battery, wind) only change that one function.
class AuctionStrategy : public Strategy {
public:
    // congestionPenalty: extra cost, in steps, for each robot met along the route.
    explicit AuctionStrategy(double congestionPenalty) : congestionPenalty_(congestionPenalty) {}

    std::string name() const override { return "Auction"; }
    std::vector<Assignment> choose(const std::vector<const Order*>& waiting,
                                   const std::vector<const Agent*>& freeRobots,
                                   const World& world) const override;

    // The robot's cost for this order, or no value if it can't reach the shelf:
    // route length + congestionPenalty x robots met along the route.
    std::optional<double> computeBid(const Agent& robot, const Order& order,
                                     const World& world) const;
    std::optional<double> computeBid(const Agent& robot, const Order& order, const World& world,
                                     const RouteTraffic& traffic) const;

    // The same, for when you already have the route to the shelf (not empty).
    // `traffic` has to be counted from this world.
    double bidForRoute(const Agent& robot, const std::vector<GridPos>& route, const World& world,
                       const RouteTraffic& traffic) const;

private:
    double congestionPenalty_;
};

}  // namespace ff
