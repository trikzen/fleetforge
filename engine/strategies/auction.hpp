#pragma once

#include <optional>

#include "engine/strategy.hpp"

namespace ff {

// First-price sealed-bid auction: every free robot works out what the order would really cost
// it and bids that; the lowest bid wins. All the intelligence is in computeBid, so smarter
// costs later (battery, wind) only change that one function.
class AuctionStrategy : public Strategy {
public:
    // congestionPenalty: extra cost, in steps, for each robot met along the route.
    explicit AuctionStrategy(double congestionPenalty) : congestionPenalty_(congestionPenalty) {}

    std::string name() const override { return "Auction"; }
    Assignment choose(const Order& order, const std::vector<const Agent*>& freeRobots,
                      const World& world) const override;

    // The robot's cost for this order, or no value if it can't reach the shelf:
    // route length + congestionPenalty x robots met along the route.
    std::optional<double> computeBid(const Agent& robot, const Order& order,
                                     const World& world) const;

private:
    double congestionPenalty_;
};

}  // namespace ff
