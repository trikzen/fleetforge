#pragma once

#include <memory>
#include <string>
#include <vector>

#include "engine/config.hpp"
#include "engine/map.hpp"
#include "engine/simulation.hpp"
#include "engine/warehouse_scenario.hpp"

namespace ff::test {

// Builds a Map from rows of text, so a test can show its map right next to it.
// Uses the same characters as the map files: # wall, S shelf, . floor, P packing,
// C charging station, X no access.
inline Map makeMap(const std::vector<std::string>& rows) {
    Map map(static_cast<int>(rows[0].size()), static_cast<int>(rows.size()));
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            switch (rows[y][x]) {
                case '#': map.set(x, y, Cell::Wall); break;
                case 'S': map.set(x, y, Cell::Shelf); break;
                case 'P': map.set(x, y, Cell::DropOff); break;
                case 'C': map.set(x, y, Cell::Charger); break;
                case 'X': map.set(x, y, Cell::NoAccess); break;
                default: break;  // floor
            }
        }
    }
    return map;
}

// maps/small_shop.txt
inline Map smallShop() {
    return makeMap({"##########",
                    "#..S..S..#",
                    "#..S..S..#",
                    "#........#",
                    "#..S..S..#",
                    "#..S..S..#",
                    "#........#",
                    "#PPPPPPPP#",
                    "##########"});
}

// The small shop with charging stations set in the side walls, like the real map file.
inline Map shopWithChargers() {
    Map map = smallShop();
    for (const int y : {3, 6}) {
        map.set(0, y, Cell::Charger);
        map.set(9, y, Cell::Charger);
    }
    return map;
}

// Long aisles, so it matters which robot gets which order.
inline Map spreadOutShop() {
    std::vector<std::string> rows(20, "#..S..S..S..S..S..S..S..#");
    rows.front() = rows.back() = "#########################";
    rows[18] = "#PPPPPPPPPPPPPPPPPPPPPPP#";
    rows[1] = rows[9] = rows[17] = "#.......................#";
    return makeMap(rows);
}

// Settings written out in full, so tests don't change when you tweak config.hpp.
inline Config testConfig() {
    Config config;
    config.seed = 42;
    config.robotCount = 10;
    config.ordersPerMinute = 20;
    config.ticksPerSecond = 5;
    config.pathfinding = PathfindingKind::Cooperative;
    config.planWindowTicks = 16;
    config.planAttempts = 3;
    config.replanAfterBlockedTicks = 3;
    config.shakeAfterBlockedTicks = 20;
    config.strategy = StrategyKind::Auction;
    config.breakdowns = false;
    config.stepsBetweenBreakdowns = 2000;
    config.repairTicks = 150;
    config.battery = false;
    config.batterySteps = 400;
    config.lowBatterySteps = 120;
    config.crawlTicks = 4;
    config.chargePerTick = 3;
    config.congestionPenalty = 2;
    config.waitingBonus = 0.1;
    config.ordersOffered = 60;
    config.popularShelves = false;
    config.shelfSkew = 1.0;
    config.variableTravel = false;
    config.slowStepPercent = 10;
    config.slowStepTicks = 2;
    config.batching = false;
    config.ordersPerTrip = 3;
    config.forecasting = false;
    config.forecastWindowSeconds = 30;
    config.forecastProcessNoise = 0.05;
    config.forecastCountNoise = 2.0;
    config.forecastStartVariance = 100;
    config.stressWarmupSeconds = 30;
    config.stressMeasureSeconds = 120;
    config.stressRobotStep = 2;
    config.stressPatience = 2;
    config.stressMinGain = 0.01;
    config.stressMaxRobots = 60;
    config.stressOrdersPerRobot = 2;
    config.jamTicks = 3;
    config.timelineStepSeconds = 10;
    config.timelineWindowSeconds = 60;
    config.recentMinutes = 5;
    config.manySeeds = 10;
    config.exportSeeds = 30;
    config.maxSavedRuns = 8;
    config.frozenAfterSeconds = 300;
    return config;
}

inline Simulation makeWarehouseSim(const Map& map, const Config& config = testConfig()) {
    return Simulation(map, std::make_unique<WarehouseScenario>(), config);
}

}  // namespace ff::test
