#pragma once

#include <functional>
#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// A* search for a shortest path from start to goal, moving up, down, left or right.
// Returns every cell on the way, start and goal included.
// Returns an empty vector if there is no way through, or start or goal isn't walkable.
// Ties are broken the same way every time, so the same input always gives the same path.
std::vector<GridPos> findPath(const Map& map, GridPos start, GridPos goal);

// Breadth-first search for the closest cell where isGoal(cell) is true, e.g. "any packing
// station". Returns the path there, start included, or an empty vector if none can be reached.
// If isBlocked is given, cells where it returns true are treated like walls (e.g. other robots).
std::vector<GridPos> findPathToNearest(const Map& map, GridPos start,
                                       const std::function<bool(GridPos)>& isGoal,
                                       const std::function<bool(GridPos)>& isBlocked = nullptr);

}  // namespace ff
