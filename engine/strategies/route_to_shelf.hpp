#pragma once

#include <vector>

#include "engine/strategy.hpp"

namespace ff {

// The shortest route from the robot to a pickup spot of the order's shelf, going round broken
// robots. Empty if there is no way.
std::vector<GridPos> routeToShelf(const Agent& robot, const Order& order, const World& world);

}  // namespace ff
