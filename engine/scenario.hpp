#pragma once

#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// The rules of one kind of world: where agents may go, how they move, where they pick up
// and drop off. The engine only talks to this interface, so a new world (drones) is a new
// class, with no change to the engine.
//
// "virtual ... = 0" means: every scenario must write its own version of this function.
class Scenario {
public:
    virtual ~Scenario() = default;

    // Can an agent stand on this cell? Must be false for cells outside the map.
    virtual bool canEnter(const Map& map, GridPos cell) const = 0;

    // The moves an agent can make in one tick, e.g. {0, -1} for one cell up.
    virtual const std::vector<GridPos>& moves() const = 0;

    // A* estimate of the steps from one cell to another. It must never be more than the
    // real number of steps, or A* stops finding the shortest path.
    virtual int estimateSteps(GridPos from, GridPos to) const = 0;

    // Can an agent standing on `spot` pick up an order from `pickup` (a shelf or depot)? Only true
    // for `pickup` itself or a cell one move away from it.
    virtual bool isPickupSpot(const Map& map, GridPos pickup, GridPos spot) const = 0;

    // Can an agent standing on `spot` deliver its order there?
    virtual bool isDropOffSpot(const Map& map, GridPos spot) const = 0;

    // Can an agent charge its battery there? Only agents that come to charge drive onto such a
    // cell, so put it where nobody has to pass: in the warehouse it is a bay in the wall.
    virtual bool isChargingSpot(const Map& map, GridPos spot) const = 0;

    // What it costs to drive this route (path[0] is the start). Auction bids are built from it.
    virtual double routeCost(const std::vector<GridPos>& path) const = 0;
};

}  // namespace ff
