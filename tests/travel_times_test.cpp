#include <gtest/gtest.h>

#include <tuple>
#include <vector>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

int countEvents(const Simulation& sim, EventType type) {
    int n = 0;
    for (const Event& e : sim.log().events()) {
        n += e.type == type ? 1 : 0;
    }
    return n;
}

// The whole log as one list, to compare two runs.
std::vector<std::tuple<std::uint64_t, EventType, int, int, int, int>> logOf(const Simulation& sim) {
    std::vector<std::tuple<std::uint64_t, EventType, int, int, int, int>> out;
    for (const Event& e : sim.log().events()) {
        out.emplace_back(e.tick, e.type, e.orderId, e.agentId, e.where.x, e.where.y);
    }
    return out;
}

Simulation run(Config config, int ticks) {
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
    return sim;
}

// Off, the chance setting does nothing and no robot is ever held up.
TEST(TravelTimes, OffChangesNothing) {
    Config config = test::testConfig();
    config.ordersPerMinute = 90;
    Config otherChance = config;
    otherChance.slowStepPercent = 50;
    const Simulation a = run(config, 2000);
    const Simulation b = run(otherChance, 2000);
    EXPECT_EQ(logOf(a), logOf(b));
    EXPECT_EQ(countEvents(a, EventType::RobotSlowed), 0);
}

// A robot held up by a slow step stays put on the next ticks, with either pathfinding method.
TEST(TravelTimes, SlowedRobotsStandStill) {
    for (const PathfindingKind kind : {PathfindingKind::Cooperative, PathfindingKind::PlainAStar}) {
        Config config = test::testConfig();
        config.ordersPerMinute = 90;
        config.pathfinding = kind;
        config.variableTravel = true;
        config.slowStepPercent = 30;
        Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
        int heldTicks = 0;
        for (int i = 0; i < 1500; ++i) {
            std::vector<std::uint64_t> slowUntil;
            for (const Agent& a : sim.agents()) {
                slowUntil.push_back(a.slowUntil);
            }
            const std::uint64_t next = sim.tick() + 1;
            sim.step();
            for (const Agent& a : sim.agents()) {
                // Held up during the tick that just ran?
                if (next < slowUntil[static_cast<std::size_t>(a.id)]) {
                    EXPECT_EQ(a.current, a.previous) << "robot " << a.id << " tick " << next;
                    ++heldTicks;
                }
            }
        }
        EXPECT_GT(heldTicks, 100);
        EXPECT_GT(countEvents(sim, EventType::RobotSlowed), 100);
        EXPECT_GT(sim.ordersDelivered(), 300);  // slower, but still working
    }
}

// Slow steps make trips longer, so orders wait longer, but the orders themselves are the same.
TEST(TravelTimes, SameOrdersLongerTrips) {
    Config config = test::testConfig();
    config.ordersPerMinute = 60;
    Config slow = config;
    slow.variableTravel = true;
    slow.slowStepPercent = 30;
    const Simulation a = run(config, 3000);
    const Simulation b = run(slow, 3000);
    std::vector<std::pair<std::uint64_t, GridPos>> ordersA, ordersB;
    for (const Event& e : a.log().events()) {
        if (e.type == EventType::OrderCreated) ordersA.push_back({e.tick, e.where});
    }
    for (const Event& e : b.log().events()) {
        if (e.type == EventType::OrderCreated) ordersB.push_back({e.tick, e.where});
    }
    EXPECT_EQ(ordersA, ordersB);
    EXPECT_LE(b.ordersDelivered(), a.ordersDelivered());
}

TEST(TravelTimes, SwitchingOffLetsEveryoneGoAndIsLogged) {
    Config config = test::testConfig();
    config.variableTravel = true;
    config.slowStepPercent = 100;  // every step is slow
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
    for (int i = 0; i < 200; ++i) {
        sim.step();
    }
    sim.setSlowStepPercent(20);
    sim.setVariableTravel(false);
    for (const Agent& a : sim.agents()) {
        EXPECT_FALSE(sim.isSlowed(a));
    }
    std::vector<std::pair<EventType, double>> switches;
    for (const Event& e : sim.log().events()) {
        if (e.type == EventType::SlowStepChanged || e.type == EventType::TravelTimesSwitched) {
            switches.push_back({e.type, e.value});
        }
    }
    const std::vector<std::pair<EventType, double>> expected = {
        {EventType::SlowStepChanged, 20}, {EventType::TravelTimesSwitched, 0}};
    EXPECT_EQ(switches, expected);
}

}  // namespace
}  // namespace ff
