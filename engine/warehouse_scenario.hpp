#pragma once

#include "engine/scenario.hpp"

namespace ff {

// Ground robots in a warehouse: they drive on floor and packing cells, move up, down,
// left or right, stop next to a shelf to pick up, and deliver to any packing station.
class WarehouseScenario : public Scenario {  // "public Scenario": it is a kind of Scenario
public:
    // "override" makes the compiler check that Scenario really has this function.
    bool canEnter(const Map& map, GridPos cell) const override;
    const std::vector<GridPos>& moves() const override;
    int estimateSteps(GridPos from, GridPos to) const override;
    bool isPickupSpot(const Map& map, GridPos pickup, GridPos spot) const override;
    bool isDropOffSpot(const Map& map, GridPos spot) const override;
    bool isChargingSpot(const Map& map, GridPos spot) const override;
    double routeCost(const std::vector<GridPos>& path) const override;
};

}  // namespace ff
