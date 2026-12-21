#pragma once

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

// What a strategy decided for one order.
struct Assignment {
    int agentId = -1;       // the robot that gets the order, or -1 for "nobody yet"
    double cost = 0;        // the winning cost, as the strategy measured it
    std::vector<Bid> bids;  // every bid, for strategies that hold an auction (logged)
};

// What a strategy may look at: the map, the rules, and every robot (busy ones too, e.g. to
// see where traffic will be). References to const: look, don't touch.
struct World {
    const Map& map;
    const Scenario& scenario;
    const std::vector<Agent>& robots;
};

// A way of deciding which free robot gets an order. The simulation asks the strategy and
// does the rest, so adding a strategy never touches the engine or the renderers.
class Strategy {
public:
    virtual ~Strategy() = default;

    virtual std::string name() const = 0;

    // freeRobots is never empty.
    virtual Assignment choose(const Order& order, const std::vector<const Agent*>& freeRobots,
                              const World& world) const = 0;
};

}  // namespace ff
