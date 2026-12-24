#include "editor/core/map_checks.hpp"

#include <algorithm>

#include "engine/fleet_planner.hpp"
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
    // The same count the simulation goes by: robots don't start on packing or charging stations.
    const int room = Simulation::roomForRobots(map, scenario);
    if (room >= robots) {
        add(Check::Level::Ok, "Room for your " + count(robots, "robot", "robots"));
    } else {
        add(Check::Level::Error, "Only " + count(room, "floor cell", "floor cells") + " for " +
                                     count(robots, "robot", "robots"));
    }
    if (packing.empty()) {
        return result;  // nowhere to measure from
    }

    // The search robots use to find their way to packing. It goes into a charging station but
    // never through one, so floor behind a charger counts as sealed off, as it is for them.
    const StepsToGoal toPacking(map, scenario, packing, {});
    const auto reached = [&](GridPos p) {
        return map.contains(p.x, p.y) && toPacking.from(p) != StepsToGoal::kUnreachable;
    };
    int lostShelves = 0;
    int sealedFloor = 0;
    for (const GridPos p : cells) {
        bool cutOff = false;
        if (map.at(p.x, p.y) == Cell::Shelf) {
            // In this world a robot picks up from a cell one move away.
            const std::vector<GridPos>& moves = scenario.moves();
            cutOff = std::none_of(moves.begin(), moves.end(), [&](GridPos d) {
                const GridPos spot{p.x + d.x, p.y + d.y};
                return reached(spot) && scenario.isPickupSpot(map, p, spot);
            });
            lostShelves += cutOff ? 1 : 0;
        } else if (scenario.canEnter(map, p) && !scenario.isChargingSpot(map, p)) {
            cutOff = !reached(p);
            sealedFloor += cutOff ? 1 : 0;
        }
        result.cutOff[static_cast<std::size_t>(p.y * map.width() + p.x)] = cutOff;
    }
    if (lostShelves > 0) {
        // Strategies only see the oldest waiting orders (Config::ordersOffered). Once those are all
        // for shelves like these, nobody gets work any more.
        add(Check::Level::Warning, count(lostShelves, "shelf", "shelves") +
                                       " robots can't reach. Orders for them pile up and can stop"
                                       " the fleet");
    }
    if (sealedFloor > 0) {
        add(Check::Level::Warning, count(sealedFloor, "floor cell", "floor cells") + " sealed off");
    }
    if (lostShelves == 0 && sealedFloor == 0) {
        add(Check::Level::Ok, "Robots can reach everything");
    }
    return result;
}

}  // namespace ff::editor
