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

}  // namespace ff
