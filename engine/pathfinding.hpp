#pragma once

#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// A* search for a shortest path from start to goal, moving up, down, left or right.
// Returns every cell on the way, start and goal included.
// Returns an empty vector if there is no way through, or start or goal isn't walkable.
// Ties are broken the same way every time, so the same input always gives the same path.
std::vector<GridPos> findPath(const Map& map, GridPos start, GridPos goal);

}  // namespace ff
