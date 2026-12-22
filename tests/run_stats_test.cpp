#include <gtest/gtest.h>

#include "engine/run_stats.hpp"
#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Event at(std::uint64_t tick, EventType type, int orderId) {
    Event e;
    e.tick = tick;
    e.type = type;
    e.orderId = orderId;
    return e;
}

// 5 ticks a second: order 0 waits 10 ticks (2 s), order 1 waits 30 (6 s), order 2 is still open.
TEST(RunStats, CountsWaitsAndGapsFromTheLog) {
    EventLog log;
    log.add(at(0, EventType::OrderCreated, 0));
    log.add(at(5, EventType::OrderCreated, 1));
    log.add(at(10, EventType::Delivered, 0));
    log.add(at(20, EventType::OrderCreated, 2));
    log.add(at(35, EventType::Delivered, 1));

    const RunStats stats = summarize(log, 300, 5, 1000);  // 60 s, never frozen
    EXPECT_EQ(stats.created, 3);
    EXPECT_EQ(stats.delivered, 2);
    EXPECT_DOUBLE_EQ(stats.deliveriesPerMinute, 2.0);
    EXPECT_DOUBLE_EQ(stats.meanWaitSeconds, 4.0);
    EXPECT_DOUBLE_EQ(stats.maxWaitSeconds, 6.0);
    EXPECT_DOUBLE_EQ(stats.oldestOpenSeconds, 56.0);   // created at tick 20, run ends at 300
    EXPECT_DOUBLE_EQ(stats.longestGapSeconds, 53.0);   // last delivery at 35, end at 300
    EXPECT_FALSE(stats.frozen);
    EXPECT_TRUE(summarize(log, 300, 5, 50).frozen);    // 53 s without a delivery, order waiting
}

TEST(RunStats, NothingWaitingIsNotFrozen) {
    EventLog log;
    log.add(at(0, EventType::OrderCreated, 0));
    log.add(at(10, EventType::Delivered, 0));
    EXPECT_FALSE(summarize(log, 10000, 5, 60).frozen);  // quiet, but there was nothing to do
}

TEST(RunStats, MatchesTheSimulationsOwnCount) {
    Simulation sim = test::makeWarehouseSim(test::smallShop());
    for (int i = 0; i < 3000; ++i) {
        sim.step();
    }
    const RunStats stats = summarize(sim.log(), sim.tick(), 5, 300);
    EXPECT_EQ(stats.delivered, sim.ordersDelivered());
    EXPECT_EQ(stats.created - stats.delivered, static_cast<int>(sim.orders().size()));
}

}  // namespace
}  // namespace ff
