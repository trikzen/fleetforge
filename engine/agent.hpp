#pragma once

#include <cstddef>
#include <vector>

#include "engine/grid_pos.hpp"

namespace ff {

enum class AgentState {
    Idle,         // no order, standing still
    ToPickup,     // driving to the shelf of its order
    ToDropOff,    // carrying its order to a packing station
    Broken,       // disabled: stands where it broke down, in everyone's way, until repaired
};

// One robot. The engine moves it a whole cell per tick.
struct Agent {
    int id = 0;
    AgentState state = AgentState::Idle;
    int orderId = -1;          // the order it is handling, or -1 for none
    bool blocked = false;      // wanted to move this tick but the next cell was taken
    int blockedTicks = 0;      // how many ticks in a row it has been blocked

    GridPos previous;  // where it was at the start of this tick (for smooth drawing)
    GridPos current;   // where it is now
    std::vector<GridPos> path;  // planned route; path[0] is the cell it started from
    std::size_t nextStep = 0;   // index in path of the next cell to drive to

    bool hasArrived() const { return nextStep >= path.size(); }
    bool isCarrying() const { return state == AgentState::ToDropOff; }
};

// The cells of broken robots. Unlike other robots they won't move out of the way, so routes
// and bids treat these cells as walls.
inline std::vector<GridPos> brokenRobotCells(const std::vector<Agent>& robots) {
    std::vector<GridPos> cells;
    for (const Agent& robot : robots) {
        if (robot.state == AgentState::Broken) {
            cells.push_back(robot.current);
        }
    }
    return cells;
}

}  // namespace ff
