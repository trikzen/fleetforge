#pragma once

#include <cstdint>

#include "engine/grid_pos.hpp"

namespace ff {

enum class OrderStatus {
    Waiting,   // appeared at a shelf, no robot yet
    Assigned,  // a robot is on its way to the shelf
    PickedUp,  // a robot is carrying it to a packing station
};

// One item to fetch from a shelf and take to a packing station.
// Delivered orders are removed from the simulation and counted.
struct Order {
    int id = 0;
    GridPos shelf;                 // the shelf cell itself (robots stop next to it)
    OrderStatus status = OrderStatus::Waiting;
    int agentId = -1;              // the robot handling it, or -1 for none
    std::uint64_t createdTick = 0;
};

}  // namespace ff
