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

std::unique_ptr<Scenario> warehouse() { return std::make_unique<WarehouseScenario>(); }

// Ten seeds in one go must be exactly ten separate runs, and their average.
TEST(HeadlessSeeds, IsTheSameAsSeparateRuns) {
    const Config config = busyConfig();
    constexpr int kSeeds = 10;
    HeadlessSeeds together(test::shopWithChargers(), warehouse, config, 5, kSeeds);
    EXPECT_EQ(together.current(), 1);
    while (!together.done()) {
        together.step();
    }
    EXPECT_EQ(together.progress(), 1);
    const RunSummary all = together.summary();
    ASSERT_EQ(all.seeds.size(), static_cast<std::size_t>(kSeeds));

    double deliveries = 0;
    double jams = 0;
    double lastMinute = 0;
    for (int i = 0; i < kSeeds; ++i) {
        Config one = config;
        one.seed = config.seed + static_cast<std::uint32_t>(i);
        const RunSummary run = runHeadless(test::shopWithChargers(), warehouse(), one, 5);
        const SeedResult& seed = all.seeds[static_cast<std::size_t>(i)];
        EXPECT_EQ(seed.seed, one.seed);
        EXPECT_EQ(seed.stats.created, run.stats.created);
        EXPECT_EQ(seed.stats.delivered, run.stats.delivered);
        EXPECT_EQ(seed.stats.meanWaitSeconds, run.stats.meanWaitSeconds);
        EXPECT_EQ(seed.stats.maxWaitSeconds, run.stats.maxWaitSeconds);
        EXPECT_EQ(seed.busyShare, run.busyShare);
        deliveries += run.stats.deliveriesPerMinute;
        jams += run.jams;
        lastMinute += run.points.back().deliveredPerMinute;
    }
    EXPECT_NEAR(all.stats.deliveriesPerMinute, deliveries / kSeeds, 1e-9);
    EXPECT_NEAR(all.jams, jams / kSeeds, 1e-9);
    EXPECT_NEAR(all.points.back().deliveredPerMinute, lastMinute / kSeeds, 1e-9);
    EXPECT_EQ(all.minutes, 5);
    EXPECT_EQ(all.config.seed, config.seed);
}

TEST(HeadlessSeeds, AveragesSkipMinutesWithoutDeliveries) {
    RunSummary a;
    a.points.resize(2);
    a.points[0].waitSeconds = std::nan("");
    a.points[1].waitSeconds = std::nan("");
    a.seeds.resize(1);
    RunSummary b = a;
    b.points[1].waitSeconds = 8;
    b.stats.frozen = true;
    const RunSummary mean = averageRuns({a, b});
    EXPECT_TRUE(std::isnan(mean.points[0].waitSeconds));
    EXPECT_EQ(mean.points[1].waitSeconds, 8);  // not 4, and not NaN
    EXPECT_TRUE(mean.stats.frozen);
    EXPECT_EQ(mean.seeds.size(), 2u);
    EXPECT_THROW(averageRuns({}), std::invalid_argument);
}

TEST(HeadlessSeeds, TooManyRobotsThrowsAtOnce) {
    Config config = test::testConfig();
    config.robotCount = 500;
    EXPECT_THROW(HeadlessSeeds(test::smallShop(), warehouse, config, 1, 10), std::runtime_error);
}

}  // namespace
}  // namespace ff
