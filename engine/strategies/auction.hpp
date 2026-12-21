#pragma once

#include <optional>

#include "engine/strategy.hpp"

namespace ff {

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

    // The same, for when you already have the route to the shelf (not empty).
    double bidForRoute(const Agent& robot, const std::vector<GridPos>& route,
                       const World& world) const;

private:
    double congestionPenalty_;
};

}  // namespace ff
