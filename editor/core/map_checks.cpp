#include "editor/core/map_checks.hpp"

#include <algorithm>
#include <set>

#include "engine/areas.hpp"
#include "engine/simulation.hpp"

namespace ff::editor {

namespace {

std::string count(int n, const std::string& one, const std::string& many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
}

}  // namespace

bool MapChecks::canRun() const {
    return std::none_of(list.begin(), list.end(),
                        [](const Check& check) { return check.level == Check::Level::Error; });
}

MapChecks checkMap(const Map& map, const Scenario& scenario, int robots) {
    MapChecks result;
    result.cutOff.assign(static_cast<std::size_t>(map.width() * map.height()), false);
    const auto add = [&](Check::Level level, const std::string& text) {
        result.list.push_back({level, text});
    };

    std::vector<GridPos> cells;
    std::vector<GridPos> packing;
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            cells.push_back({x, y});
            if (scenario.isDropOffSpot(map, {x, y})) {
                packing.push_back({x, y});
            }
        }
    }
    const int shelves = static_cast<int>(std::count_if(
        cells.begin(), cells.end(), [&](GridPos p) { return map.at(p.x, p.y) == Cell::Shelf; }));

    if (shelves > 0) {
        add(Check::Level::Ok, count(shelves, "shelf", "shelves"));
    } else {
        add(Check::Level::Error, "No shelves, so there is nothing to pick up");
    }
    if (!packing.empty()) {
        add(Check::Level::Ok,
            count(static_cast<int>(packing.size()), "packing station", "packing stations"));
    } else {
        add(Check::Level::Error, "No packing station to deliver to");
    }
    // The same count the simulation goes by: robots don't start on packing or charging stations, or
    // where they are sealed off from the work. Without any work the other errors say what is wrong.
    const Areas areas(map, scenario);
    const int room = Simulation::roomForRobots(map, scenario);
    if (!areas.anyHasWork()) {
        // nothing to add
    } else if (room >= robots) {
        add(Check::Level::Ok, "Room for your " + count(robots, "robot", "robots"));
    } else {
        add(Check::Level::Error, "Only " + count(room, "floor cell", "floor cells") + " for " +
                                     count(robots, "robot", "robots"));
    }
    if (packing.empty()) {
        return result;  // nowhere to measure from
    }

    // The simulation goes by the same areas when it decides which shelves get orders and where
    // robots start.
    std::set<int> workAreas;  // areas with a shelf and a packing station
    int lostShelves = 0;
    int sealedFloor = 0;
    for (const GridPos p : cells) {
        bool cutOff = false;
        if (map.at(p.x, p.y) == Cell::Shelf) {
            const std::vector<int> reachedFrom = areas.ofShelf(map, scenario, p);
            workAreas.insert(reachedFrom.begin(), reachedFrom.end());
            cutOff = reachedFrom.empty();
            lostShelves += cutOff ? 1 : 0;
        } else if (areas.at(p) != Areas::kNone) {
            // With no work anywhere, only mark what has no packing station: not the whole map.
            cutOff = areas.anyHasWork() ? !areas.hasWork(areas.at(p))
                                        : !areas.canDeliver(areas.at(p));
            sealedFloor += cutOff ? 1 : 0;
        }
        result.cutOff[static_cast<std::size_t>(p.y * map.width() + p.x)] = cutOff;
    }
    if (lostShelves > 0 && lostShelves == shelves) {
        add(Check::Level::Error, "Robots can't reach any shelf");
    } else if (lostShelves > 0) {
        add(Check::Level::Warning,
            count(lostShelves, "shelf", "shelves") + " out of reach: no orders");
    }
    if (workAreas.size() > 1) {
        add(Check::Level::Warning, std::to_string(workAreas.size()) +
                                       " separate areas. One without robots gets no orders");
    }
    if (sealedFloor > 0) {
        add(Check::Level::Warning, count(sealedFloor, "floor cell", "floor cells") + " sealed off");
    }
    if (lostShelves == 0 && sealedFloor == 0 && workAreas.size() <= 1) {
        add(Check::Level::Ok, "Robots can reach everything");
    }
    return result;
}

}  // namespace ff::editor
