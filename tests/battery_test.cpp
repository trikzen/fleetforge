#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <vector>

#include "engine/pathfinding.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Config batteryConfig() {
    Config config = test::testConfig();
    config.battery = true;
    config.ordersPerMinute = 100;
    return config;
}

int countEvents(const Simulation& sim, EventType type) {
    const auto& events = sim.log().events();
    return static_cast<int>(std::count_if(events.begin(), events.end(),
                                          [type](const Event& e) { return e.type == type; }));
}

bool onCharger(const Simulation& sim, const Agent& agent) {
    return sim.scenario().isChargingSpot(sim.map(), agent.current);
}

// The switch must not change anything while it is off, or older measurements stop counting.
TEST(Battery, OffIsTheSameAsAMapWithoutChargers) {
    for (const PathfindingKind kind : {PathfindingKind::PlainAStar, PathfindingKind::Cooperative}) {
        Config config = test::testConfig();
        config.pathfinding = kind;
        config.robotCount = 25;
        config.ordersPerMinute = 100;
        Simulation with = test::makeWarehouseSim(test::shopWithChargers(), config);
        Simulation without = test::makeWarehouseSim(test::smallShop(), config);
        for (int tick = 0; tick < 2000; ++tick) {
            with.step();
            without.step();
            for (std::size_t i = 0; i < with.agents().size(); ++i) {
                ASSERT_EQ(with.agents()[i].current, without.agents()[i].current) << "tick " << tick;
            }
        }
        EXPECT_FALSE(with.batteryOn());
    }
}

TEST(Battery, NoBatteriesOnAMapWithoutChargers) {
    Simulation sim = test::makeWarehouseSim(test::smallShop(), batteryConfig());
    EXPECT_FALSE(sim.batteryOn());
    for (int i = 0; i < 1000; ++i) {
        sim.step();
    }
    EXPECT_EQ(sim.batteryLevel(sim.agents()[0]), 1.0);
}

class BatteryInBothModes : public ::testing::TestWithParam<PathfindingKind> {};

// Every step costs one, and only robots that came to charge stand in a station, one at a time.
TEST_P(BatteryInBothModes, RobotsDrainAndCharge) {
    Config config = batteryConfig();
    config.pathfinding = GetParam();
    Simulation sim = test::makeWarehouseSim(test::shopWithChargers(), config);
    for (int tick = 0; tick < 6000; ++tick) {
        const std::vector<Agent> before = sim.agents();
        sim.step();
        std::set<std::pair<int, int>> claimed;
        for (std::size_t i = 0; i < before.size(); ++i) {
            const Agent& robot = sim.agents()[i];
            const int cost = robot.current != robot.previous ? 1 : 0;
            if (before[i].state != AgentState::Charging) {
                ASSERT_EQ(robot.battery, before[i].battery - cost) << "tick " << tick;
            }
            if (robot.state == AgentState::ToCharger || robot.state == AgentState::Charging) {
                ASSERT_TRUE(claimed.insert({robot.charger.x, robot.charger.y}).second)
                    << "two robots for one station at tick " << tick;
            }
            if (onCharger(sim, robot) && !onCharger(sim, before[i])) {
                ASSERT_EQ(robot.state, AgentState::Charging) << "tick " << tick;
            }
        }
    }
    EXPECT_GT(countEvents(sim, EventType::ChargingDone), 10);
    EXPECT_EQ(countEvents(sim, EventType::BatteryEmpty), 0);
    EXPECT_GT(sim.ordersDelivered(), 1900);  // 20 simulated minutes, 2000 orders
}

// Turning it off in the middle sends everybody back to work, and nobody stays in a station.
TEST_P(BatteryInBothModes, CanBeSwitchedDuringTheRun) {
    Config config = batteryConfig();
    config.pathfinding = GetParam();
    config.batterySteps = 200;  // so there are robots charging when it is switched off
    Simulation sim = test::makeWarehouseSim(test::shopWithChargers(), config);
    int wasCharging = 0;
    for (int round = 0; round < 10; ++round) {
        sim.setBattery(true);
        for (int i = 0; i < 400 + 10 * round; ++i) {
            sim.step();
        }
        for (const Agent& robot : sim.agents()) {
            wasCharging += robot.state == AgentState::Charging ? 1 : 0;
        }
        sim.setBattery(false);
        for (int i = 0; i < 50; ++i) {
            sim.step();
        }
        for (const Agent& robot : sim.agents()) {
            EXPECT_FALSE(onCharger(sim, robot)) << "round " << round;
            EXPECT_NE(robot.state, AgentState::Charging);
            EXPECT_NE(robot.state, AgentState::ToCharger);
        }
    }
    EXPECT_GT(wasCharging, 0);  // otherwise this tested nothing
}

INSTANTIATE_TEST_SUITE_P(Modes, BatteryInBothModes,
                         ::testing::Values(PathfindingKind::PlainAStar,
                                           PathfindingKind::Cooperative));

// A tiny battery, so everybody runs empty. They must crawl on instead of blocking the shop.
TEST(Battery, EmptyRobotsCrawlToACharger) {
    Config config = batteryConfig();
    config.batterySteps = 30;
    config.lowBatterySteps = 5;
    Simulation sim = test::makeWarehouseSim(test::shopWithChargers(), config);
    for (int i = 0; i < 6000; ++i) {
        sim.step();
    }
    EXPECT_GT(countEvents(sim, EventType::BatteryEmpty), 0);
    const int before = sim.ordersDelivered();
    for (int i = 0; i < 1500; ++i) {
        sim.step();
    }
    EXPECT_GT(sim.ordersDelivered() - before, 50);
}

// Stations next to each other look like a side lane. Routes must not go through it.
TEST(Battery, RoutesNeverGoThroughAStation) {
    const Map map = test::makeMap({"..#..",  //
                                   ".CCC.",  //
                                   "..#..",  //
                                   "....."});
    const WarehouseScenario warehouse;
    // Straight through the stations it would be 4 steps. Round the wall it is 8.
    EXPECT_EQ(findPath(map, warehouse, {0, 1}, {4, 1}).size(), 9u);
    const StepsToGoal steps(map, warehouse, {{4, 1}}, {});
    EXPECT_EQ(steps.from({0, 1}), 8);
    EXPECT_EQ(findPath(map, warehouse, {0, 1}, {1, 1}).size(), 2u);  // but it can end in one
}

}  // namespace
}  // namespace ff
