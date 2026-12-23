#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>

#include "engine/run_summary.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Config busyConfig() {
    Config config = test::testConfig();
    config.robotCount = 15;
    config.ordersPerMinute = 100;
    config.battery = true;
    config.breakdowns = true;
    config.popularShelves = true;
    config.variableTravel = true;
    return config;
}

// A run card from the Run button must be exactly what you would have seen live.
TEST(RunSummary, HeadlessIsTheSameAsWatchingIt) {
    const Config config = busyConfig();
    constexpr int kMinutes = 10;
    Simulation live = test::makeWarehouseSim(test::shopWithChargers(), config);
    RunTimeline timeline(config);
    for (int i = 1; i <= kMinutes * 60 * 5; ++i) {
        live.step();
        if (i % 7 == 0) {  // the app updates once per frame, after any number of ticks
            timeline.update(live.log(), live.tick());
        }
    }
    timeline.update(live.log(), live.tick());
    const RunSummary watched = summarizeRun(config, live.log(), timeline, live.tick());
    const RunSummary headless = runHeadless(
        test::shopWithChargers(), std::make_unique<WarehouseScenario>(), config, kMinutes);

    EXPECT_GT(headless.stats.delivered, 0);
    EXPECT_EQ(headless.minutes, kMinutes);
    EXPECT_EQ(headless.stats.created, watched.stats.created);
    EXPECT_EQ(headless.stats.delivered, watched.stats.delivered);
    EXPECT_EQ(headless.stats.meanWaitSeconds, watched.stats.meanWaitSeconds);
    EXPECT_EQ(headless.stats.maxWaitSeconds, watched.stats.maxWaitSeconds);
    EXPECT_EQ(headless.busyShare, watched.busyShare);
    EXPECT_EQ(headless.jams, watched.jams);
    EXPECT_FALSE(headless.changedDuringRun);
    ASSERT_EQ(headless.points.size(), watched.points.size());
    for (std::size_t i = 0; i < headless.points.size(); ++i) {
        const TimelinePoint& a = headless.points[i];
        const TimelinePoint& b = watched.points[i];
        EXPECT_EQ(a.deliveredPerMinute, b.deliveredPerMinute);
        EXPECT_EQ(a.busyRobots, b.busyRobots);
        EXPECT_EQ(a.jams, b.jams);
        // Not ==, because NaN ("nothing delivered") isn't equal to anything, itself included.
        EXPECT_TRUE(a.waitSeconds == b.waitSeconds ||
                    (std::isnan(a.waitSeconds) && std::isnan(b.waitSeconds)));
    }
}

TEST(RunSummary, StepsUpToTheEndAndNoFurther) {
    HeadlessRun run(test::smallShop(), std::make_unique<WarehouseScenario>(), test::testConfig(), 1);
    EXPECT_EQ(run.progress(), 0);
    for (int i = 0; i < 150; ++i) {
        run.step();
    }
    EXPECT_DOUBLE_EQ(run.progress(), 0.5);
    EXPECT_FALSE(run.done());
    for (int i = 0; i < 1000; ++i) {
        run.step();
    }
    EXPECT_TRUE(run.done());
    EXPECT_EQ(run.progress(), 1);
    EXPECT_EQ(run.summary().minutes, 1);
}

TEST(RunSummary, TooManyRobotsThrows) {
    Config config = test::testConfig();
    config.robotCount = 500;
    EXPECT_THROW(runHeadless(test::smallShop(), std::make_unique<WarehouseScenario>(), config, 1),
                 std::runtime_error);
}

}  // namespace
}  // namespace ff
