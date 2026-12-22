#pragma once

#include "engine/strategies/auction.hpp"

namespace ff {

// Every free robot bids on every waiting order, and then all the orders are handed out at once,
// so that the total cost is as low as possible. The plain auction goes order by order, oldest
// first: the first order can take a robot that the second one needed much more.
//
// The bids are the plain auction's, so the only difference is who decides: see DEVLOG.md #5.
class GlobalAuctionStrategy : public Strategy {
public:
    // waitingBonus: with more orders than robots, some have to wait. Each tick an order has
    // waited makes it this many steps cheaper, so far-away orders get their turn too.
    GlobalAuctionStrategy(double congestionPenalty, double waitingBonus)
        : auction_(congestionPenalty), waitingBonus_(waitingBonus) {}

    std::string name() const override { return "Global auction"; }
    std::vector<Assignment> choose(const std::vector<const Order*>& waiting,
                                   const std::vector<const Agent*>& freeRobots,
                                   const World& world) const override;

private:
    AuctionStrategy auction_;  // works out the bids
    double waitingBonus_;
};

}  // namespace ff
