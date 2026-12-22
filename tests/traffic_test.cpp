#include <gtest/gtest.h>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Orders come all at once, and nothing after that. Returns how many got delivered.
int deliveredAfterRush(const Map& map, std::uint32_t seed, int robots, int orders, int ticks) {
    Config config = test::testConfig();
    config.seed = seed;
    config.robotCount = robots;
    config.ordersPerMinute = 0;
    Simulation sim = test::makeWarehouseSim(map, config);
    sim.rushHour(orders);
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
    return sim.ordersDelivered();
}

// After a rush, idle robots fill the packing row. Boxed in by each other they couldn't step
// aside, so the last robots never got to deliver (DEVLOG.md #3).
TEST(Traffic, ParkedRobotsShuffleUpForTheLastDeliveries) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        EXPECT_EQ(deliveredAfterRush(test::smallShop(), seed, 10, 100, 6000), 100)
            << "seed " << seed;
    }
}

// A robot that backed out of a doorway used to slip straight back in ahead of the robot it
// made room for, forever (DEVLOG.md #3).
TEST(Traffic, ADoorwayDoesNotFreezeTheFleet) {
    const Map doorway = test::makeMap({"###########",  //
                                       "#..S...S..#",  //
                                       "#..S...S..#",  //
                                       "#.........#",  //
                                       "#####.#####",  //
                                       "#.........#",  //
                                       "#PPPPPPPPP#",  //
                                       "###########"});
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        EXPECT_EQ(deliveredAfterRush(doorway, seed, 6, 50, 6000), 50) << "seed " << seed;
    }
}

// 30 robots on 48 cells, with more orders than it used to manage. This froze before v1.2.
TEST(Traffic, ACrowdedShopKeepsDelivering) {
    for (std::uint32_t seed = 1; seed <= 5; ++seed) {
        Config config = test::testConfig();
        config.seed = seed;
        config.robotCount = 30;
        config.ordersPerMinute = 150;
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        for (int i = 0; i < 3000; ++i) {  // 10 simulated minutes, 1500 orders
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered(), 1450) << "seed " << seed;
    }
}

// The two ways of finding a path, and switching between them during the run.
enum class Mode { PlainAStar, Cooperative, Switching };

class TrafficInEveryMode : public ::testing::TestWithParam<Mode> {};

// Break, repair, add and remove robots in the middle of the traffic. Whatever happens, robots
// may never share a cell, swap places, or move while broken.
TEST_P(TrafficInEveryMode, StaysSafeWhenTheFleetChanges) {
    Config config = test::testConfig();
    config.pathfinding = GetParam() == Mode::PlainAStar ? PathfindingKind::PlainAStar
                                                        : PathfindingKind::Cooperative;
    config.robotCount = 20;
    config.ordersPerMinute = 120;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    for (int tick = 0; tick < 2000; ++tick) {
        if (tick % 40 == 0) {
            sim.breakRandomRobot();
        }
        if (GetParam() == Mode::Switching && tick % 30 == 29) {
            sim.setPathfinding(tick % 60 == 29 ? PathfindingKind::PlainAStar
                                               : PathfindingKind::Cooperative);
        }
        if (tick % 200 == 199) {
            for (std::size_t id = 0; id < sim.agents().size(); ++id) {
                sim.repairRobot(static_cast<int>(id));
            }
            sim.setRobotCount(tick % 400 == 199 ? 12 : 25);
        }
        sim.step();
        const auto& robots = sim.agents();
        for (std::size_t i = 0; i < robots.size(); ++i) {
            if (robots[i].state == AgentState::Broken) {
                ASSERT_EQ(robots[i].current, robots[i].previous) << "tick " << tick;
            }
            for (std::size_t j = i + 1; j < robots.size(); ++j) {
                ASSERT_NE(robots[i].current, robots[j].current) << "tick " << tick;
                ASSERT_FALSE(robots[i].current == robots[j].previous &&
                             robots[j].current == robots[i].previous)
                    << "swapped places at tick " << tick;
            }
        }
    }
    EXPECT_GT(sim.ordersDelivered(), 300);
}

INSTANTIATE_TEST_SUITE_P(Modes, TrafficInEveryMode,
                         ::testing::Values(Mode::PlainAStar, Mode::Cooperative, Mode::Switching));

// Plain A* on its own must still get a normal day's work done: this is the v1.1 yield rule.
TEST(Traffic, PlainAStarStillDelivers) {
    for (std::uint32_t seed = 1; seed <= 5; ++seed) {
        Config config = test::testConfig();
        config.seed = seed;
        config.pathfinding = PathfindingKind::PlainAStar;
        config.ordersPerMinute = 50;
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        for (int i = 0; i < 6000; ++i) {  // 20 simulated minutes, 1000 orders
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered(), 970) << "seed " << seed;
    }
}

// Switching halfway through a rush loses no order and delivers none twice.
TEST(Traffic, SwitchingPathfindingKeepsEveryOrder) {
    for (std::uint32_t seed = 1; seed <= 10; ++seed) {
        Config config = test::testConfig();
        config.seed = seed;
        config.ordersPerMinute = 0;
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        sim.rushHour(100);
        for (int tick = 0; tick < 3000; ++tick) {
            if (tick % 50 == 25) {
                sim.setPathfinding(tick % 100 == 25 ? PathfindingKind::PlainAStar
                                                    : PathfindingKind::Cooperative);
            }
            sim.step();
        }
        EXPECT_EQ(sim.ordersDelivered(), 100) << "seed " << seed;
        EXPECT_TRUE(sim.orders().empty()) << "seed " << seed;
    }
}

}  // namespace
}  // namespace ff
