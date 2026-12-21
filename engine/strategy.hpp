#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/agent.hpp"
#include "engine/map.hpp"
#include "engine/order.hpp"
#include "engine/scenario.hpp"

namespace ff {

// One robot's offer to take an order: what it would cost it (lower is better).
struct Bid {
    int agentId = -1;
    double cost = 0;
};

// One order, and the robot that gets it.
struct Assignment {
    int orderId = -1;
    int agentId = -1;
    double cost = 0;        // the winning cost, as the strategy measured it
    std::vector<Bid> bids;  // every bid, for strategies that hold an auction (logged)
};

// What a strategy may look at: the map, the rules, and every robot (busy ones too, e.g. to
// see where traffic will be). References to const: look, don't touch.
struct World {
    const Map& map;
    const Scenario& scenario;
    const std::vector<Agent>& robots;
    std::uint64_t tick = 0;  // now, e.g. to see how long an order has waited
};

// A way of deciding which free robot gets which order. The simulation asks the strategy and
// does the rest, so adding a strategy never touches the engine or the renderers.
class Strategy {
public:
    virtual ~Strategy() = default;

    virtual std::string name() const = 0;

    // Hands out one or more of the waiting orders (oldest first in the list). Both lists have
    // at least one entry. Only give an order to a robot that can get to the shelf.
    // The simulation then asks again with what is left, until this returns nothing. So a
    // strategy can go one order at a time, and see the routes of the robots it just sent off.
    virtual std::vector<Assignment> choose(const std::vector<const Order*>& waiting,
                                           const std::vector<const Agent*>& freeRobots,
                                           const World& world) const = 0;
};

}  // namespace ff
