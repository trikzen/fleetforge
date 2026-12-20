#pragma once

#include <cstddef>
#include <vector>

#include "engine/grid_pos.hpp"

namespace ff {

// One robot. The engine moves it a whole cell per tick.
struct Agent {
    GridPos previous;  // where it was at the start of this tick (for smooth drawing)
    GridPos current;   // where it is now
    GridPos target;    // where it is heading
    std::vector<GridPos> path;  // planned route; path[0] is the cell it started from
    std::size_t nextStep = 0;   // index in path of the next cell to drive to

    bool hasArrived() const { return nextStep >= path.size(); }
};

}  // namespace ff
