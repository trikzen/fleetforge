#include "engine/areas.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <utility>

#include "engine/pathfinding.hpp"
#include "tests/test_helpers.hpp"

namespace ff {
namespace {

using test::makeMap;

const WarehouseScenario kWarehouse;

// Every pathfinding method with every strategy.
void forEveryFleet(const std::function<void(Config)>& run) {
    for (const PathfindingKind kind : {PathfindingKind::Cooperative, PathfindingKind::PlainAStar}) {
        for (const StrategyKind strategy : kAllStrategies) {
            Config config = test::testConfig();
            config.pathfinding = kind;
            config.strategy = strategy;
            run(config);
        }
    }
}

// The shelves that got an order so far, as (x, y).
std::set<std::pair<int, int>> shelvesWithOrders(const Simulation& sim) {
    std::set<std::pair<int, int>> shelves;
    for (const Event& event : sim.log().events()) {
        if (event.type == EventType::OrderCreated) {
            shelves.insert({event.where.x, event.where.y});
        }
    }
    return shelves;
}

// Three rows of shelves with a no access zone in the aisle on the right.
Map shopWithZone() {
    return makeMap({"############",
                    "#..........#",
                    "#.SSS.XX.S.#",
                    "#.....XX...#",
                    "#.SSS.XX.S.#",
                    "#..........#",
                    "#.PPPPPP...#",
                    "############"});
}

TEST(NoAccess, RobotsNeverStandInAZone) {
    const Map map = shopWithZone();
    forEveryFleet([&](Config config) {
        config.ordersPerMinute = 60;
        config.breakdowns = true;
        config.stepsBetweenBreakdowns = 500;
        config.variableTravel = true;
        config.forecasting = true;
        Simulation sim = test::makeWarehouseSim(map, config);
        for (int i = 0; i < 5000; ++i) {
            for (const Agent& agent : sim.agents()) {
                ASSERT_NE(map.at(agent.current.x, agent.current.y), Cell::NoAccess);
            }
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered(), 100);
    });
}

TEST(NoAccess, RobotsNeverStartInAZone) {
    Map map = shopWithZone();
    Config config = test::testConfig();
    config.robotCount = Simulation::roomForRobots(map, kWarehouse);
    Simulation full = test::makeWarehouseSim(map, config);  // a robot on every free cell
    for (const Agent& agent : full.agents()) {
        EXPECT_NE(map.at(agent.current.x, agent.current.y), Cell::NoAccess);
    }
    full.setRobotCount(config.robotCount + 5);
    EXPECT_EQ(static_cast<int>(full.agents().size()), config.robotCount);  // no room left
}

TEST(NoAccess, RoutesGoRoundAZone) {
    const Map open = makeMap({".....", ".....", "....."});
    const Map zone = makeMap({"..X..", "..X..", "....."});
    EXPECT_EQ(findPath(open, kWarehouse, {0, 0}, GridPos{4, 0}).size(), 5u);
    EXPECT_EQ(findPath(zone, kWarehouse, {0, 0}, GridPos{4, 0}).size(), 9u);
}

TEST(Areas, WallsZonesAndChargersSplitAMap) {
    const Map map = makeMap({"#########",
                             "#S.X.C.S#",
                             "#P.X.#P.#",
                             "#########"});
    const Areas areas(map, kWarehouse);
    EXPECT_EQ(areas.count(), 3);
    EXPECT_NE(areas.at({2, 1}), areas.at({4, 1}));
    EXPECT_EQ(areas.at({3, 1}), Areas::kNone);  // the zone
    EXPECT_EQ(areas.at({5, 1}), Areas::kNone);  // the charger
    EXPECT_EQ(areas.at({-1, 0}), Areas::kNone);
    EXPECT_TRUE(areas.canDeliver(areas.at({2, 1})));
    EXPECT_FALSE(areas.canDeliver(areas.at({4, 1})));
    EXPECT_EQ(areas.ofShelf(map, kWarehouse, {1, 1}).size(), 1u);
    EXPECT_EQ(areas.ofRobot(kWarehouse, {5, 1}).size(), 2u);  // drives out on either side
}

// 7 of 23 shelves out of reach, as in the blocks and rooms people draw: 1 in the middle of each
// solid block and 5 behind the zone.
Map mapWithLostShelves() {
    return makeMap({"####################",
                    "#..............X.SS#",
                    "#.SSS..SSS.....X.SS#",
                    "#.SSS..SSS.....X.S.#",
                    "#.SSS..SSS.....XXXX#",
                    "#..................#",
                    "#..................#",
                    "#.PPPPPPPPPP.......#",
                    "####################"});
}

TEST(UnreachableShelves, GetNoOrdersAndTheFleetKeepsGoing) {
    const Map map = mapWithLostShelves();
    const Areas areas(map, kWarehouse);
    forEveryFleet([&](Config config) {
        for (const bool popular : {false, true}) {
            config.robotCount = 8;
            config.ordersPerMinute = 50;
            config.popularShelves = popular;
            Simulation sim = test::makeWarehouseSim(map, config);
            sim.rushHour(100);
            for (int i = 0; i < 20 * 300; ++i) {
                sim.step();
            }
            const int early = sim.ordersDelivered();
            for (int i = 0; i < 10 * 300; ++i) {
                sim.step();
            }
            EXPECT_GT(sim.ordersDelivered() - early, 400);  // of 500 in the last 10 minutes
            const auto used = shelvesWithOrders(sim);
            EXPECT_EQ(used.size(), 16u);
            for (const auto& [x, y] : used) {
                EXPECT_FALSE(areas.ofShelf(map, kWarehouse, {x, y}).empty());
            }
            EXPECT_EQ(sim.popularityRank({3, 3}), 0);  // the middle of a block
        }
    });
}

TEST(UnreachableShelves, AMapWithNoneInReachIsRefused) {
    const Map map = makeMap({"######", "#S.X.#", "#..XP#", "######"});
    EXPECT_THROW(test::makeWarehouseSim(map), std::runtime_error);
}

// Two halves that both work. With one robot, only its own half gets orders.
TEST(SeparateAreas, OnlyThoseWithARobotGetOrders) {
    const Map map = makeMap({"###########",
                             "#S...X...S#",
                             "#....X....#",
                             "#S...X...S#",
                             "#PPP.X.PPP#",
                             "###########"});
    forEveryFleet([&](Config config) {
        config.robotCount = 1;
        Simulation sim = test::makeWarehouseSim(map, config);
        const bool left = sim.agents()[0].current.x < 5;
        sim.rushHour(50);
        for (int i = 0; i < 3000; ++i) {
            sim.step();
        }
        for (const auto& [x, y] : shelvesWithOrders(sim)) {
            EXPECT_EQ(x < 5, left) << y;
        }
        EXPECT_GT(sim.ordersDelivered(), 60);

        sim.setRobotCount(12);  // now both halves have some
        sim.rushHour(50);
        EXPECT_EQ(shelvesWithOrders(sim).size(), 4u);
        // And back: the orders waiting in the empty half don't hold up the other one.
        sim.setRobotCount(1);
        const int before = sim.ordersDelivered();
        for (int i = 0; i < 3000; ++i) {
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered() - before, 30);
    });
}

// One robot in a room with many orders falls behind. That must not take the other room's orders
// out of the oldest `ordersOffered`, which is all a strategy sees.
TEST(SeparateAreas, ALongQueueInOneDoesNotStopTheOther) {
    const Map map = makeMap({"##############",
                             "#S.XS.......S#",
                             "#S.XS.......S#",
                             "#P.XPPPPPPPPP#",
                             "##############"});
    forEveryFleet([&](Config config) {
        config.ordersPerMinute = 200;
        // Find a start with one or two robots on the left and the rest on the right.
        config.robotCount = 6;
        for (config.seed = 1; config.seed < 200; ++config.seed) {
            const Simulation tryOut = test::makeWarehouseSim(map, config);
            const auto left = std::count_if(tryOut.agents().begin(), tryOut.agents().end(),
                                            [](const Agent& a) { return a.current.x < 3; });
            if (left == 1) {
                break;
            }
        }
        Simulation sim = test::makeWarehouseSim(map, config);
        for (int i = 0; i < 6000; ++i) {
            sim.step();
        }
        int right = 0;
        for (const Event& event : sim.log().events()) {
            right += event.type == EventType::Delivered && event.tick > 4500 && event.where.x > 3;
        }
        EXPECT_GT(right, 100);  // 5 minutes
    });
}

// A robot in a room without packing could pick up from the shelf in the wall, and then hold the
// order for ever.
TEST(SeparateAreas, ARobotThatCannotDeliverGetsNoOrders) {
    const Map map = makeMap({"#########",
                             "#...S...#",
                             "#...#...#",
                             "#...#PPP#",
                             "#########"});
    forEveryFleet([&](Config config) {
        config.robotCount = 8;
        Simulation sim = test::makeWarehouseSim(map, config);
        for (int i = 0; i < 3000; ++i) {
            sim.step();
            for (const Agent& agent : sim.agents()) {
                ASSERT_TRUE(agent.current.x > 3 || agent.orderId == -1);
            }
        }
        EXPECT_GT(sim.ordersDelivered(), 50);
    });
}

}  // namespace
}  // namespace ff
