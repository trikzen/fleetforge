#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/run_stats.hpp"
#include "engine/run_timeline.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Event at(std::uint64_t tick, EventType type, int orderId = -1, double value = 0) {
    Event e;
    e.tick = tick;
    e.type = type;
    e.orderId = orderId;
    e.value = value;
    return e;
}

// testConfig: 5 ticks a second, a point every 10 s (50 ticks), each about the last 60 s.

TEST(RunTimeline, StartsEmpty) {
    RunTimeline timeline(test::testConfig());
    timeline.update(EventLog{}, 0);
    EXPECT_TRUE(timeline.points().empty());
    EXPECT_EQ(timeline.mostWaiting(), 0);
    EXPECT_DOUBLE_EQ(timeline.longestWaitSeconds(), 0);
}

TEST(RunTimeline, CountsTheLastMinute) {
    EventLog log;
    log.add(at(1, EventType::OrderCreated, 0));
    log.add(at(1, EventType::OrderAssigned, 0));
    log.add(at(2, EventType::OrderCreated, 1));
    log.add(at(2, EventType::OrderAssigned, 1));
    log.add(at(21, EventType::Delivered, 0));  // 20 ticks: 4 s
    log.add(at(42, EventType::Delivered, 1));  // 40 ticks: 8 s
    log.add(at(45, EventType::RobotJammed));

    RunTimeline timeline(test::testConfig());
    timeline.update(log, 401);
    ASSERT_EQ(timeline.points().size(), 8u);

    const TimelinePoint& first = timeline.points()[0];
    EXPECT_NEAR(first.minute, 1.0 / 6, 1e-9);
    EXPECT_NEAR(first.deliveredPerMinute, 12, 1e-9);  // 2 in the first 10 s
    EXPECT_NEAR(first.ordersPerMinute, 12, 1e-9);
    EXPECT_NEAR(first.waitSeconds, 6, 1e-9);
    EXPECT_EQ(first.jams, 1);

    EXPECT_NEAR(timeline.points()[5].deliveredPerMinute, 2, 1e-9);  // 2 in a full minute
    // At 70 s the first 10 s are more than a minute ago.
    EXPECT_NEAR(timeline.points()[6].deliveredPerMinute, 0, 1e-9);
    EXPECT_TRUE(std::isnan(timeline.points()[6].waitSeconds));
    EXPECT_EQ(timeline.points()[6].jams, 0);

    EXPECT_DOUBLE_EQ(timeline.longestWaitSeconds(), 8);
    EXPECT_EQ(timeline.jams(), 1);
    EXPECT_EQ(timeline.mostWaiting(), 0);  // both got a robot in the tick they appeared
}

// A click between two ticks is logged at the tick that just ended, after update() has seen it.
TEST(RunTimeline, ARushHourOnTheLastTickOfAStepStillCountsInThatStep) {
    EventLog log;
    RunTimeline timeline(test::testConfig());
    timeline.update(log, 50);
    EXPECT_TRUE(timeline.points().empty());

    log.add(at(50, EventType::RushHour, -1, 2));
    log.add(at(50, EventType::OrderCreated, 0));
    log.add(at(50, EventType::OrderCreated, 1));
    log.add(at(51, EventType::OrderCreated, 2));  // an ordinary order again
    timeline.update(log, 101);

    ASSERT_EQ(timeline.points().size(), 2u);
    EXPECT_NEAR(timeline.points()[0].ordersPerMinute, 0, 1e-9);  // the rush isn't the order rate
    EXPECT_NEAR(timeline.points()[1].ordersPerMinute, 3, 1e-9);  // 1 in 20 s
    ASSERT_EQ(timeline.rushHours().size(), 1u);
    EXPECT_NEAR(timeline.rushHours()[0], 1.0 / 6, 1e-9);
    EXPECT_EQ(timeline.mostWaiting(), 3);
}

// Against a real run, updated at uneven moments like the app does at different speeds.
TEST(RunTimeline, AgreesWithTheRunHoweverOftenItIsUpdated) {
    Config config = test::testConfig();
    config.ordersPerMinute = 150;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    RunTimeline often(config);
    RunTimeline rarely(config);
    int mostWaiting = 0;
    for (int i = 1; i <= 3001; ++i) {
        sim.step();
        if (i == 1500) {
            sim.rushHour(100);
            sim.breakRandomRobot();  // gives its order back
        }
        int waiting = 0;
        for (const Order& order : sim.orders()) {
            waiting += order.status == OrderStatus::Waiting ? 1 : 0;
        }
        mostWaiting = std::max(mostWaiting, i <= 3000 ? waiting : 0);
        often.update(sim.log(), sim.tick());
        if (i % 700 == 0) {
            rarely.update(sim.log(), sim.tick());
        }
    }
    rarely.update(sim.log(), sim.tick());

    ASSERT_EQ(often.points().size(), 60u);
    ASSERT_EQ(rarely.points().size(), 60u);
    double delivered = 0;
    for (std::size_t i = 0; i < often.points().size(); ++i) {
        EXPECT_DOUBLE_EQ(often.points()[i].deliveredPerMinute, rarely.points()[i].deliveredPerMinute);
        EXPECT_EQ(often.points()[i].jams, rarely.points()[i].jams);
        if (i % 6 == 5) {  // every full minute, without overlap
            delivered += often.points()[i].deliveredPerMinute;
        }
    }
    EXPECT_NEAR(delivered, sim.ordersDelivered(), 3);  // the last tick isn't in a point yet
    EXPECT_EQ(often.mostWaiting(), mostWaiting);
    const RunStats stats = summarize(sim.log(), sim.tick(), config.ticksPerSecond, 300);
    EXPECT_DOUBLE_EQ(often.longestWaitSeconds(), stats.maxWaitSeconds);
}

// One jam per wait, after jamTicks ticks in a row, with both pathfinding methods.
TEST(RunTimeline, JamsAreLoggedOncePerLongWait) {
    for (const PathfindingKind kind : {PathfindingKind::PlainAStar, PathfindingKind::Cooperative}) {
        Config config = test::testConfig();
        config.robotCount = 25;
        config.ordersPerMinute = 200;
        config.pathfinding = kind;
        Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
        std::vector<int> waited(25, 0);
        int expected = 0;
        for (int i = 0; i < 3000; ++i) {
            sim.step();
            for (const Agent& robot : sim.agents()) {
                int& ticks = waited[static_cast<std::size_t>(robot.id)];
                ticks = robot.blocked ? ticks + 1 : 0;
                expected += ticks == config.jamTicks ? 1 : 0;
            }
        }
        RunTimeline timeline(config);
        timeline.update(sim.log(), sim.tick());
        EXPECT_EQ(timeline.jams(), expected);
        if (kind == PathfindingKind::PlainAStar) {
            EXPECT_GT(timeline.jams(), 0);  // cooperative A* hardly ever waits this long here
        }
    }
}

}  // namespace
}  // namespace ff
