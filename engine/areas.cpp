#include "engine/areas.hpp"

#include <algorithm>
#include <queue>

namespace ff {

namespace {

void addOnce(std::vector<int>& areas, int area) {
    if (std::find(areas.begin(), areas.end(), area) == areas.end()) {
        areas.push_back(area);
    }
}

}  // namespace

// Flood fill: from every cell that has no area yet, walk to all cells that can be reached.
Areas::Areas(const Map& map, const Scenario& scenario)
    : width_(map.width()),
      height_(map.height()),
      area_(static_cast<std::size_t>(map.width() * map.height()), kNone) {
    const auto canDrive = [&](GridPos p) {
        return scenario.canEnter(map, p) && !scenario.isChargingSpot(map, p);
    };
    const auto areaOf = [&](GridPos p) -> int& {  // a reference, so it can be assigned to
        return area_[static_cast<std::size_t>(p.y * width_ + p.x)];
    };
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            if (!canDrive({x, y}) || areaOf({x, y}) != kNone) {
                continue;
            }
            const int area = count();
            hasDropOff_.push_back(false);
            std::queue<GridPos> frontier;
            frontier.push({x, y});
            areaOf({x, y}) = area;
            while (!frontier.empty()) {
                const GridPos here = frontier.front();
                frontier.pop();
                if (scenario.isDropOffSpot(map, here)) {
                    hasDropOff_.back() = true;
                }
                for (const GridPos d : scenario.moves()) {
                    const GridPos next{here.x + d.x, here.y + d.y};
                    if (canDrive(next) && areaOf(next) == kNone) {
                        areaOf(next) = area;
                        frontier.push(next);
                    }
                }
            }
        }
    }
    hasWork_.assign(hasDropOff_.size(), false);
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            if (map.at(x, y) == Cell::Shelf) {
                for (const int area : ofShelf(map, scenario, {x, y})) {
                    hasWork_[static_cast<std::size_t>(area)] = true;
                }
            }
        }
    }
}

int Areas::at(GridPos cell) const {
    if (cell.x < 0 || cell.y < 0 || cell.x >= width_ || cell.y >= height_) {
        return kNone;
    }
    return area_[static_cast<std::size_t>(cell.y * width_ + cell.x)];
}

bool Areas::canDeliver(int area) const {
    return area != kNone && hasDropOff_[static_cast<std::size_t>(area)];
}

bool Areas::hasWork(int area) const {
    return area != kNone && hasWork_[static_cast<std::size_t>(area)];
}

bool Areas::anyHasWork() const {
    return std::find(hasWork_.begin(), hasWork_.end(), true) != hasWork_.end();
}

std::vector<int> Areas::ofShelf(const Map& map, const Scenario& scenario, GridPos shelf) const {
    std::vector<int> areas;
    const auto tryFrom = [&](GridPos spot) {
        if (canDeliver(at(spot)) && scenario.isPickupSpot(map, shelf, spot)) {
            addOnce(areas, at(spot));
        }
    };
    // Scenario::isPickupSpot() promises that a pick-up spot is never further away than this.
    tryFrom(shelf);
    for (const GridPos d : scenario.moves()) {
        tryFrom({shelf.x + d.x, shelf.y + d.y});
    }
    return areas;
}

std::vector<int> Areas::ofRobot(const Scenario& scenario, GridPos cell) const {
    if (at(cell) != kNone) {
        return {at(cell)};
    }
    std::vector<int> areas;
    for (const GridPos d : scenario.moves()) {
        const int area = at({cell.x + d.x, cell.y + d.y});
        if (area != kNone) {
            addOnce(areas, area);
        }
    }
    return areas;
}

}  // namespace ff
