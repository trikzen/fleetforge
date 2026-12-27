#pragma once

#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/scenario.hpp"

namespace ff {

// Splits a map into areas: groups of cells a robot can drive between. Most maps are one area;
// walls or no access zones can cut a map into several. This is the one place that decides which
// shelves robots can reach and where robots may start: the simulation makes no orders for the other
// shelves and puts no robots in the other areas, and the map editor warns about both.
//
// Charging stations belong to no area, because no route goes through one.
class Areas {
public:
    static constexpr int kNone = -1;

    Areas(const Map& map, const Scenario& scenario);

    int count() const { return static_cast<int>(hasDropOff_.size()); }
    // The area this cell is in, or kNone if robots can't drive there (also outside the map).
    int at(GridPos cell) const;
    // Can a robot in this area deliver what it picks up? False for kNone.
    bool canDeliver(int area) const;
    // Is there work for a robot in this area: a shelf it can reach and a packing station to bring
    // the order to? False for kNone.
    bool hasWork(int area) const;
    bool anyHasWork() const;

    // The areas an order from this shelf can be picked up in and delivered in. Empty: robots
    // can't reach the shelf. Two if it stands between two areas.
    std::vector<int> ofShelf(const Map& map, const Scenario& scenario, GridPos shelf) const;
    // The area a robot on this cell is in. From a charging station it can drive out into any
    // area next to it.
    std::vector<int> ofRobot(const Scenario& scenario, GridPos cell) const;

private:
    int width_;
    int height_;
    std::vector<int> area_;         // one per cell, row after row
    std::vector<bool> hasDropOff_;  // one per area
    std::vector<bool> hasWork_;     // one per area
};

}  // namespace ff
