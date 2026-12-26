#pragma once

#include <optional>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// Which way a charger faces: one step from it, away from the wall behind it. Chargers in a row all
// face the same way. No value: there is no wall behind it, so no room for a tower.
std::optional<GridPos> chargerFacing(const Map& map, GridPos charger);

}  // namespace ff
