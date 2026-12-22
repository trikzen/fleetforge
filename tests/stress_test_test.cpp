#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Short rounds, so the test is quick.
Config quickStress() {
    Config config = test::testConfig();
    config.robotCount = 2;
    config.ordersPerMinute = 300;  // far more than the fleet can do, so robots are the limit
    config.stressWarmupSeconds = 10;
    config.stressMeasureSeconds = 60;
    config.stressRobotStep = 2;
    config.stressPatience = 2;
    config.stressMinGain = 0.01;
    config.stressMaxRobots = 40;
    return config;
}

Simulation runUntilDone(const Config& config) {
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
    sim.startStressTest();
    for (int i = 0; i < 100000 && sim.stressTest().running(); ++i) {
        sim.step();
    }
    return sim;
}

TEST(StressTest, AddsRobotsUntilDeliveriesStopRising) {
    const Simulation sim = runUntilDone(quickStress());
    const StressTest& test = sim.stressTest();
    ASSERT_EQ(test.phase, StressTest::Phase::Done);
    EXPECT_GT(test.bestRobots, 2);
    EXPECT_GT(test.bestRate, 0);
    EXPECT_EQ(static_cast<int>(sim.agents().size()), test.bestRobots);  // back at the peak

    // Logged: started, one measurement per round, the best among them, and the peak.
    std::vector<double> measured;
    int started = 0;
    double done = -1;
    for (const Event& e : sim.log().events()) {
        if (e.type == EventType::StressTestStarted) ++started;
        if (e.type == EventType::StressTestMeasured) measured.push_back(e.value);
        if (e.type == EventType::StressTestDone) done = e.value;
    }
    EXPECT_EQ(started, 1);
    EXPECT_EQ(static_cast<int>(measured.size()), test.rounds);
    EXPECT_EQ(done, test.bestRobots);
    EXPECT_DOUBLE_EQ(*std::max_element(measured.begin(), measured.end()), test.bestRate);
    // It stopped because the last rounds didn't beat the best (or it hit the top).
    EXPECT_TRUE(test.roundsWithoutGain >= 2 || test.bestRobots == 40);
}

TEST(StressTest, StopsAtTheMaximum) {
    Config config = quickStress();
    config.stressMaxRobots = 6;
    const Simulation sim = runUntilDone(config);
    EXPECT_EQ(sim.stressTest().phase, StressTest::Phase::Done);
    EXPECT_LE(static_cast<int>(sim.agents().size()), 6);
    EXPECT_LE(sim.stressTest().rounds, 3);  // 2, 4, 6 robots
}

TEST(StressTest, SameSeedSameResult) {
    const Simulation a = runUntilDone(quickStress());
    const Simulation b = runUntilDone(quickStress());
    EXPECT_EQ(a.stressTest().bestRobots, b.stressTest().bestRobots);
    EXPECT_EQ(a.stressTest().bestRate, b.stressTest().bestRate);
    EXPECT_EQ(a.log().events().size(), b.log().events().size());
}

}  // namespace
}  // namespace ff
