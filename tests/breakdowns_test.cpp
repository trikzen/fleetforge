#include <gtest/gtest.h>

#include <algorithm>

#include "loaders/text_map_loader.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Config breakdownConfig() {
    Config config = test::testConfig();
    config.breakdowns = true;
    config.stepsBetweenBreakdowns = 300;  // often, so the tests see plenty
    config.repairTicks = 50;
    return config;
}

// Every random breakdown is repaired exactly repairTicks later, and the orders still get done.
TEST(Breakdowns, RobotsBreakAndAreRepairedOnTime) {
    Config config = breakdownConfig();
    config.ordersPerMinute = 100;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    for (int i = 0; i < 3000; ++i) {  // 10 simulated minutes, 1000 orders
        sim.step();
    }
    EXPECT_GT(sim.ordersDelivered(), 950);

    std::vector<std::uint64_t> brokeAt(sim.agents().size(), 0);
    int breakdowns = 0;
    for (const Event& e : sim.log().events()) {
        const auto robot = static_cast<std::size_t>(e.agentId);
        if (e.type == EventType::RobotBroken) {
            EXPECT_EQ(e.value, 1);  // all of them at random
            brokeAt[robot] = e.tick;
            ++breakdowns;
        }
        if (e.type == EventType::RobotRepaired) {
            EXPECT_EQ(e.tick, brokeAt[robot] + 50);
        }
    }
    EXPECT_GT(breakdowns, 20);
}

// The narrow aisle is one cell wide: a breakdown there blocks the way, but only until the repair.
TEST(Breakdowns, TheNarrowAisleKeepsGoing) {
    for (const PathfindingKind kind : {PathfindingKind::PlainAStar, PathfindingKind::Cooperative}) {
        Config config = breakdownConfig();
        config.pathfinding = kind;
        config.ordersPerMinute = 0;
        Simulation sim = test::makeWarehouseSim(
            loadTextMap(std::string(FLEETFORGE_SOURCE_DIR) + "/maps/narrow_aisle.txt"), config);
        sim.rushHour(100);
        for (int i = 0; i < 15000 && !sim.orders().empty(); ++i) {
            sim.step();
        }
        EXPECT_EQ(sim.ordersDelivered(), 100);
    }
}

// Steps until the robot works again, and returns how many ticks that took (at most `limit`).
int ticksUntilRepaired(Simulation& sim, int id, int limit) {
    int ticks = 0;
    while (sim.agents()[static_cast<std::size_t>(id)].state == AgentState::Broken && ticks < limit) {
        sim.step();
        ++ticks;
    }
    return ticks;
}

// A robot you break by hand is repaired like any other, random breakdowns on or off.
TEST(Breakdowns, ARobotBrokenByHandIsRepairedOnTime) {
    for (const bool random : {false, true}) {
        Config config = breakdownConfig();
        config.breakdowns = random;
        config.stepsBetweenBreakdowns = 1000000;  // practically never by itself
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        for (int i = 0; i < 100; ++i) {
            sim.step();
        }
        sim.breakRobot(3);
        EXPECT_EQ(sim.log().events().back().value, 0);  // the log still knows it was you
        EXPECT_EQ(ticksUntilRepaired(sim, 3, 500), 50);
        sim.setRepairTicks(20);
        sim.breakRobot(3);
        sim.setRepairTicks(200);  // only for robots that break from now on
        EXPECT_EQ(ticksUntilRepaired(sim, 3, 500), 20);
    }
}

TEST(Breakdowns, ARobotCanBeFixedEarlyAndBreakAgain) {
    Config config = breakdownConfig();
    config.breakdowns = false;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    sim.breakRobot(3);
    for (int i = 0; i < 30; ++i) {
        sim.step();
    }
    sim.repairRobot(3);
    EXPECT_NE(sim.agents()[3].state, AgentState::Broken);
    sim.breakRobot(3);  // a full repair again, not what was left of the first
    EXPECT_EQ(ticksUntilRepaired(sim, 3, 500), 50);
}

// Whoever broke them.
TEST(Breakdowns, SwitchingOffRepairsEveryRobot) {
    Config config = breakdownConfig();
    config.repairTicks = 100000;  // no repair by itself during the test
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    const auto broken = [&] {
        return std::count_if(sim.agents().begin(), sim.agents().end(),
                             [](const Agent& a) { return a.state == AgentState::Broken; });
    };
    sim.breakRobot(0);
    for (int i = 0; i < 3000 && broken() < 3; ++i) {
        sim.step();
    }
    ASSERT_GE(broken(), 3);
    sim.setBreakdowns(false);
    EXPECT_EQ(broken(), 0);
}

// A robot broken by hand in the only way through used to stop the whole fleet for good.
TEST(Breakdowns, ABreakByHandInTheNarrowAisleIsOnlyABlockForAWhile) {
    const Map map = loadTextMap(std::string(FLEETFORGE_SOURCE_DIR) + "/maps/narrow_aisle.txt");
    for (const PathfindingKind kind : {PathfindingKind::PlainAStar, PathfindingKind::Cooperative}) {
        Config config = test::testConfig();
        config.pathfinding = kind;
        Simulation sim = test::makeWarehouseSim(map, config);
        const auto inTheAisle = [](const Agent& a) { return a.current == GridPos{14, 11}; };
        auto robot = sim.agents().end();
        for (int i = 0; i < 3000 && robot == sim.agents().end(); ++i) {
            sim.step();
            robot = std::find_if(sim.agents().begin(), sim.agents().end(), inTheAisle);
        }
        ASSERT_NE(robot, sim.agents().end());
        sim.breakRobot(robot->id);
        for (int i = 0; i < 150; ++i) {
            sim.step();
        }
        const int before = sim.ordersDelivered();
        for (int i = 0; i < 1500; ++i) {  // 5 minutes at 20 orders a minute
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered() - before, 80);
    }
}

// A new repair time counts for breakdowns from then on.
TEST(Breakdowns, RepairTimeCanBeChanged) {
    Config config = breakdownConfig();
    config.ordersPerMinute = 100;  // plenty of driving, so plenty of breakdowns
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    sim.setRepairTicks(20);
    EXPECT_EQ(sim.repairTicks(), 20);
    for (int i = 0; i < 2000; ++i) {
        sim.step();
    }
    std::vector<std::uint64_t> brokeAt(sim.agents().size(), 0);
    int repairs = 0;
    for (const Event& e : sim.log().events()) {
        const auto robot = static_cast<std::size_t>(e.agentId);
        if (e.type == EventType::RobotBroken) {
            brokeAt[robot] = e.tick;
        }
        if (e.type == EventType::RobotRepaired) {
            EXPECT_EQ(e.tick, brokeAt[robot] + 20);
            ++repairs;
        }
    }
    EXPECT_GT(repairs, 5);
}

// More often means more breakdowns.
TEST(Breakdowns, FrequencyCanBeChanged) {
    const auto breakdownsWith = [](int steps) {
        Config config = breakdownConfig();
        config.ordersPerMinute = 100;
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        sim.setStepsBetweenBreakdowns(steps);
        EXPECT_EQ(sim.stepsBetweenBreakdowns(), steps);
        for (int i = 0; i < 2000; ++i) {
            sim.step();
        }
        int count = 0;
        for (const Event& e : sim.log().events()) {
            count += e.type == EventType::RobotBroken ? 1 : 0;
        }
        return count;
    };
    EXPECT_GT(breakdownsWith(100), 2 * breakdownsWith(1000));
}

}  // namespace
}  // namespace ff
