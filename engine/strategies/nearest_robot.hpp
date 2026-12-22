#pragma once

#include "engine/strategy.hpp"

namespace ff {

// The simple baseline: the free robot closest to the shelf as the crow flies
// (the scenario's estimate, ignoring walls and shelves) gets the order, oldest order first.
class NearestRobotStrategy : public Strategy {
public:
    std::string name() const override { return "Nearest robot"; }
    std::vector<Assignment> choose(const std::vector<const Order*>& waiting,
                                   const std::vector<const Agent*>& freeRobots,
                                   const World& world) const override;
};

}  // namespace ff
