#include <gtest/gtest.h>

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

// A robot you break by hand stays broken until you fix it, breakdowns on or not.
TEST(Breakdowns, ARobotBrokenByHandWaitsForYou) {
    Config config = breakdownConfig();
    config.stepsBetweenBreakdowns = 1000000;  // practically never by itself
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    sim.breakRobot(3);
    for (int i = 0; i < 500; ++i) {
        sim.step();
    }
    EXPECT_EQ(sim.agents()[3].state, AgentState::Broken);
    sim.repairRobot(3);
    EXPECT_NE(sim.agents()[3].state, AgentState::Broken);
}

// Switching breakdowns off repairs the robots that broke at random, and only those.
TEST(Breakdowns, SwitchingOffRepairsRandomBreakdowns) {
    Config config = breakdownConfig();
    config.repairTicks = 100000;  // no repair by itself during the test
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    sim.breakRobot(0);
    int random = 0;
    for (int i = 0; i < 3000 && random < 3; ++i) {
        sim.step();
        random = 0;
        for (const Agent& robot : sim.agents()) {
            random += robot.state == AgentState::Broken && robot.id != 0 ? 1 : 0;
        }
    }
    ASSERT_GT(random, 0);
    sim.setBreakdowns(false);
    for (const Agent& robot : sim.agents()) {
        EXPECT_EQ(robot.state == AgentState::Broken, robot.id == 0) << "robot " << robot.id;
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
