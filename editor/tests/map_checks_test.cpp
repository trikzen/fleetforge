#include "editor/core/map_checks.hpp"

#include <gtest/gtest.h>

#include <algorithm>

#include "editor/core/map_document.hpp"
#include "tests/test_helpers.hpp"

namespace ff::editor {
namespace {

using test::makeMap;

MapChecks check(const Map& map, int robots = 1) {
    return checkMap(map, WarehouseScenario(), robots);
}

bool says(const MapChecks& checks, Check::Level level, const std::string& text) {
    return std::any_of(checks.list.begin(), checks.list.end(),
                       [&](const Check& c) { return c.level == level && c.text == text; });
}

const std::string kOneLost = "1 shelf out of reach: no orders";

int cutOffCells(const MapChecks& checks) {
    return static_cast<int>(std::count(checks.cutOff.begin(), checks.cutOff.end(), true));
}

// What Run promises: if the checks allow it the simulation starts, and if not it would throw.
void expectSameAsSimulation(const Map& map, int robots) {
    Config config = test::testConfig();
    config.robotCount = robots;
    if (check(map, robots).canRun()) {
        EXPECT_NO_THROW(test::makeWarehouseSim(map, config));
    } else {
        EXPECT_THROW(test::makeWarehouseSim(map, config), std::runtime_error);
    }
}

TEST(MapChecks, AGoodMapHasOnlyOks) {
    const MapChecks checks = check(test::smallShop(), 10);
    EXPECT_TRUE(checks.canRun());
    EXPECT_TRUE(says(checks, Check::Level::Ok, "8 shelves"));
    EXPECT_TRUE(says(checks, Check::Level::Ok, "8 packing stations"));
    EXPECT_TRUE(says(checks, Check::Level::Ok, "Room for your 10 robots"));
    EXPECT_TRUE(says(checks, Check::Level::Ok, "Robots can reach everything"));
    EXPECT_EQ(cutOffCells(checks), 0);
}

TEST(MapChecks, NoShelfOrNoPackingStationBlocksRun) {
    const Map noShelf = makeMap({"#####", "#...#", "#.P.#", "#####"});
    const Map noPacking = makeMap({"#####", "#.S.#", "#...#", "#####"});
    EXPECT_TRUE(says(check(noShelf), Check::Level::Error,
                     "No shelves, so there is nothing to pick up"));
    EXPECT_TRUE(says(check(noPacking), Check::Level::Error, "No packing station to deliver to"));
    for (const Map& map : {noShelf, noPacking, blankMap(6, 6)}) {
        EXPECT_FALSE(check(map).canRun());
        expectSameAsSimulation(map, 1);
    }
}

TEST(MapChecks, RobotsNeedOneFloorCellEach) {
    // Three floor cells; packing and charging stations are no place to start.
    const Map map = makeMap({"####C#", "#S...#", "#PPPP#", "######"});
    EXPECT_TRUE(check(map, 3).canRun());
    EXPECT_FALSE(check(map, 4).canRun());
    EXPECT_TRUE(says(check(map, 4), Check::Level::Error, "Only 3 floor cells for 4 robots"));
    expectSameAsSimulation(map, 3);
    expectSameAsSimulation(map, 4);
}

TEST(MapChecks, SealedOffShelvesAndFloorAreWarningsAndMarked) {
    const Map map = makeMap({"########",
                             "#.S.#.S#",
                             "#...#..#",
                             "#PPP####",
                             "########"});
    const MapChecks checks = check(map, 2);
    EXPECT_TRUE(checks.canRun());
    EXPECT_TRUE(says(checks, Check::Level::Warning, kOneLost));
    EXPECT_TRUE(says(checks, Check::Level::Warning, "3 floor cells sealed off"));
    EXPECT_EQ(cutOffCells(checks), 4);
    EXPECT_TRUE(checks.cutOff[1 * 8 + 6]);
    expectSameAsSimulation(map, 2);
}

TEST(MapChecks, AShelfInTheMiddleOfABlockCannotBeReached) {
    const MapChecks checks = check(makeMap({"#######", "#.....#", "#.SSS.#", "#.SSS.#", "#.SSS.#",
                                            "#..P..#", "#######"}));
    EXPECT_TRUE(says(checks, Check::Level::Warning, kOneLost));
    EXPECT_TRUE(checks.cutOff[3 * 7 + 3]);
}

// Robots don't start in the sealed room, so its floor is no room for them.
TEST(MapChecks, SealedOffFloorIsNoRoomForRobots) {
    const Map map = makeMap({"########", "#S.X...#", "#..X...#", "#PPX...#", "########"});
    EXPECT_TRUE(check(map, 3).canRun());
    EXPECT_TRUE(says(check(map, 4), Check::Level::Error, "Only 3 floor cells for 4 robots"));
    expectSameAsSimulation(map, 3);
    expectSameAsSimulation(map, 4);
}

// A room with packing but no shelf has no work either.
TEST(MapChecks, ARoomWithoutAShelfIsSealedOff) {
    const MapChecks checks = check(makeMap({"########", "#S.X...#", "#PPX.PP#", "########"}));
    EXPECT_TRUE(checks.canRun());
    EXPECT_TRUE(says(checks, Check::Level::Warning, "6 floor cells sealed off"));
}

// Robots drive into a charging station to charge, and never through one.
TEST(MapChecks, AChargerIsNotAWayThrough) {
    const MapChecks checks = check(makeMap({"#######", "#P..C.#", "#S..#S#", "#######"}));
    EXPECT_TRUE(says(checks, Check::Level::Warning, kOneLost));
    EXPECT_TRUE(says(checks, Check::Level::Warning, "1 floor cell sealed off"));
    EXPECT_FALSE(checks.cutOff[1 * 7 + 4]);  // the charger itself is fine
}

TEST(MapChecks, ANoAccessZoneIsNotSealedOffFloor) {
    Map map = test::smallShop();
    const int room = Simulation::roomForRobots(map, WarehouseScenario());
    map.set(1, 1, Cell::NoAccess);
    map.set(4, 3, Cell::NoAccess);
    const MapChecks checks = check(map, room - 2);
    EXPECT_TRUE(says(checks, Check::Level::Ok, "Robots can reach everything"));
    EXPECT_EQ(cutOffCells(checks), 0);
    EXPECT_FALSE(check(map, room - 1).canRun());  // two places fewer to start on
}

TEST(MapChecks, WhatANoAccessZoneCutsOffIsMarked) {
    const Map map = makeMap({"########", "#S.X..S#", "#..X...#", "#PPX...#", "########"});
    const MapChecks checks = check(map, 2);
    EXPECT_TRUE(checks.canRun());
    EXPECT_TRUE(says(checks, Check::Level::Warning, kOneLost));
    EXPECT_TRUE(says(checks, Check::Level::Warning, "8 floor cells sealed off"));
    EXPECT_FALSE(checks.cutOff[1 * 8 + 3]);  // the zone itself is fine
}

TEST(MapChecks, NoShelfInReachBlocksRun) {
    const Map map = makeMap({"######", "#S.X.#", "#..XP#", "######"});
    EXPECT_FALSE(check(map).canRun());
    EXPECT_TRUE(says(check(map), Check::Level::Error, "Robots can't reach any shelf"));
    expectSameAsSimulation(map, 1);
}

TEST(MapChecks, SeparateAreasThatBothWorkAreAWarning) {
    const Map map = makeMap({"#######", "#S.X.S#", "#P.X.P#", "#######"});
    const MapChecks checks = check(map, 2);
    EXPECT_TRUE(checks.canRun());
    EXPECT_TRUE(says(checks, Check::Level::Warning,
                     "2 separate areas. One without robots gets no orders"));
    EXPECT_EQ(cutOffCells(checks), 0);
}

// Amber means "it runs", so it must.
TEST(MapChecks, AMapWithWarningsKeepsRunning) {
    const Map map = makeMap({"###########",
                             "#...S#..S.#",
                             "#.S..#....#",
                             "#....#....#",
                             "C.PPP###.##",
                             "###########"});
    for (const PathfindingKind kind : {PathfindingKind::Cooperative, PathfindingKind::PlainAStar}) {
        for (const StrategyKind strategy : kAllStrategies) {
            Config config = test::testConfig();
            config.robotCount = 6;
            config.pathfinding = kind;
            config.strategy = strategy;
            config.battery = true;
            config.forecasting = true;
            config.breakdowns = true;
            ASSERT_TRUE(check(map, config.robotCount).canRun());
            Simulation sim = test::makeWarehouseSim(map, config);
            for (int i = 0; i < 3000; ++i) {
                sim.step();
            }
            EXPECT_GT(sim.ordersDelivered(), 0);
        }
    }
}

}  // namespace
}  // namespace ff::editor
