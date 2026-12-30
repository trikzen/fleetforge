#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/grid_pos.hpp"

namespace ff {

enum class AgentState {
    Idle,         // no order, standing still
    ToPickup,     // driving to the shelf of its order
    ToDropOff,    // carrying its order, or orders, to a packing station
    ToCharger,    // battery low, driving to its charging station
    Charging,     // standing in its charging station until the battery is full
    Broken,       // disabled: stands where it broke down, in everyone's way, until repaired
};

// One robot. The engine moves it a whole cell per tick.
struct Agent {
    int id = 0;
    AgentState state = AgentState::Idle;
    int orderId = -1;          // the order it is handling, or -1 for none. With several on board
                               // (batching): the one it is fetching, or else the first it picked up
    std::vector<int> onBoard;  // ids of the orders it carries, first picked up first
    int battery = 0;           // steps it can still drive; only counts with batteries on
    std::uint64_t repairAt = 0;  // broken: repaired at this tick
    GridPos charger;           // ToCharger and Charging: the station it has claimed
    std::uint64_t slowUntil = 0;  // variable travel times: held up until this tick
    bool parking = false;      // forecasting: idle, on its way to wait next to parkShelf
    GridPos parkShelf;
    bool blocked = false;      // has somewhere to go but had to wait this tick, to let others pass
    int waitedTicks = 0;       // how many ticks in a row `blocked` has been true; for the stats
    int blockedTicks = 0;      // yield rule only: how many ticks in a row it has been blocked

    GridPos previous;  // where it was at the start of this tick (for smooth drawing)
    GridPos current;   // where it is now
    std::vector<GridPos> path;  // the route ahead; path[0] is where it is now
    std::size_t nextStep = 0;   // index in path of the next cell to drive to

    // Also on its way to another shelf, with an order on board already.
    bool isCarrying() const { return state == AgentState::ToDropOff || !onBoard.empty(); }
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
