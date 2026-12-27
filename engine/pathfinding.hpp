#pragma once

#include <functional>
#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/scenario.hpp"

namespace ff {

// A* search for a shortest path from start to goal, using the scenario's moves and estimate.
// Returns every cell on the way, start and goal included.
// Returns an empty vector if there is no way through, or start or goal can't be entered.
// Ties are broken the same way every time, so the same input always gives the same path.
std::vector<GridPos> findPath(const Map& map, const Scenario& scenario, GridPos start,
                              GridPos goal);

// The same, but to whichever of the goals is closest, e.g. "any packing station".
// If isBlocked is given, cells where it returns true are treated like walls (e.g. other
// robots). The start is allowed even if it is blocked.
std::vector<GridPos> findPath(const Map& map, const Scenario& scenario, GridPos start,
                              const std::vector<GridPos>& goals,
                              const std::function<bool(GridPos)>& isBlocked = nullptr);

// Breadth-first search for the closest cell where isGoal(cell) is true, e.g. "any packing
// station". Returns the path there, start included, or an empty vector if none can be reached.
// If isBlocked is given, cells where it returns true are treated like walls (e.g. other robots).
std::vector<GridPos> findPathToNearest(const Map& map, const Scenario& scenario, GridPos start,
                                       const std::function<bool(GridPos)>& isGoal,
                                       const std::function<bool(GridPos)>& isBlocked = nullptr);

// The cells a robot can pick up from this shelf at. Only looks at the shelf's cell and the ones one move
// away: Scenario::isPickupSpot() promises that there are no others.
std::vector<GridPos> pickupSpots(const Map& map, const Scenario& scenario, GridPos shelf);

// The same search, but it doesn't stop at a goal: it goes over the whole map once and remembers
// the way to every cell. Much faster if you need routes from one place to many goals.
class RoutesFrom {
public:
    RoutesFrom(const Map& map, const Scenario& scenario, GridPos start,
               const std::function<bool(GridPos)>& isBlocked = nullptr);

    // To the nearest of these cells: exactly what findPathToNearest returns from the same start.
    std::vector<GridPos> toNearest(const std::vector<GridPos>& goals) const;

private:
    int width_;
    std::vector<int> reachedAs_;        // for each cell, how-manieth it was reached; -1 = never
    std::vector<int> cameFrom_;         // for each cell, the one before it on the way there
};

}  // namespace ff
