#include "engine/warehouse_scenario.hpp"

#include <cstdlib>

namespace ff {

bool WarehouseScenario::canEnter(const Map& map, GridPos cell) const {
    if (!map.contains(cell.x, cell.y)) {
        return false;
    }
    const Cell type = map.at(cell.x, cell.y);
    return type == Cell::Floor || type == Cell::DropOff || type == Cell::Charger;
}

const std::vector<GridPos>& WarehouseScenario::moves() const {
    // static: made once, the first time this runs, then shared by every call.
    static const std::vector<GridPos> kMoves = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    return kMoves;
}

// Manhattan distance: the steps needed if nothing were in the way.
int WarehouseScenario::estimateSteps(GridPos from, GridPos to) const {
    return std::abs(from.x - to.x) + std::abs(from.y - to.y);
}

// Shelves can't be driven onto, so a robot picks up from a cell right next to one.
bool WarehouseScenario::isPickupSpot(const Map& map, GridPos pickup, GridPos spot) const {
    return canEnter(map, spot) && !isChargingSpot(map, spot) && estimateSteps(pickup, spot) == 1;
}

bool WarehouseScenario::isDropOffSpot(const Map& map, GridPos spot) const {
    return map.contains(spot.x, spot.y) && map.at(spot.x, spot.y) == Cell::DropOff;
}

bool WarehouseScenario::isChargingSpot(const Map& map, GridPos spot) const {
    return map.contains(spot.x, spot.y) && map.at(spot.x, spot.y) == Cell::Charger;
}

// v1.0: cost = number of steps. Later: congestion, battery.
double WarehouseScenario::routeCost(const std::vector<GridPos>& path) const {
    return path.empty() ? 0.0 : static_cast<double>(path.size() - 1);
}

}  // namespace ff
