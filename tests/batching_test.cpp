#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <utility>
#include <vector>

#include "engine/run_stats.hpp"
#include "engine/run_timeline.hpp"
#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

Config batchingConfig(int perTrip = 3) {
    Config config = test::testConfig();
    config.batching = true;
    config.ordersPerTrip = perTrip;
    config.ordersPerMinute = 300;  // more than the fleet can handle, so there is always more to fetch
    return config;
}

std::vector<std::pair<std::uint64_t, int>> deliveries(const EventLog& log) {
    std::vector<std::pair<std::uint64_t, int>> list;
    for (const Event& e : log.events()) {
        if (e.type == EventType::Delivered) {
            list.push_back({e.tick, e.orderId});
        }
    }
    return list;
}

// How many orders each trip had, by the tick and the robot of the delivery.
std::map<std::pair<std::uint64_t, int>, int> tripSizes(const EventLog& log) {
    std::map<std::pair<std::uint64_t, int>, int> trips;
    for (const Event& e : log.events()) {
        if (e.type == EventType::Delivered) {
            ++trips[{e.tick, e.agentId}];
        }
    }
    return trips;
}

void run(Simulation& sim, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
}

TEST(Batching, OffEveryTripIsOneOrder) {
    Config config = batchingConfig();
    config.batching = false;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    run(sim, 3000);
    ASSERT_GT(sim.ordersDelivered(), 0);
    for (const auto& [trip, orders] : tripSizes(sim.log())) {
        EXPECT_EQ(orders, 1);
    }
    EXPECT_DOUBLE_EQ(summarize(sim.log(), sim.tick(), 5, 300).ordersPerTrip, 1);
}

// The switch may add nothing of its own: on, with one order per trip, is the same run as off.
TEST(Batching, OneOrderPerTripIsTheSameAsOff) {
    Config off = batchingConfig(1);
    off.batching = false;
    Simulation without = test::makeWarehouseSim(test::spreadOutShop(), off);
    Simulation with = test::makeWarehouseSim(test::spreadOutShop(), batchingConfig(1));
    run(without, 3000);
    run(with, 3000);
    EXPECT_EQ(deliveries(with.log()), deliveries(without.log()));
}

TEST(Batching, FillsTripsButNeverOverTheMost) {
    for (const PathfindingKind pathfinding :
         {PathfindingKind::Cooperative, PathfindingKind::PlainAStar}) {
        for (int most = 2; most <= 4; ++most) {
            Config config = batchingConfig(most);
            config.pathfinding = pathfinding;
            Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
            int fullest = 0;
            for (int i = 0; i < 3000; ++i) {
                sim.step();
                for (const Agent& robot : sim.agents()) {
                    ASSERT_LE(static_cast<int>(robot.onBoard.size()), most);
                }
            }
            for (const auto& [trip, orders] : tripSizes(sim.log())) {
                fullest = std::max(fullest, orders);
            }
            EXPECT_EQ(fullest, most);
        }
    }
}

TEST(Batching, DeliversMoreWhenOrdersPileUp) {
    Config off = batchingConfig();
    off.batching = false;
    Simulation without = test::makeWarehouseSim(test::spreadOutShop(), off);
    Simulation with = test::makeWarehouseSim(test::spreadOutShop(), batchingConfig());
    run(without, 6000);
    run(with, 6000);
    EXPECT_GT(with.ordersDelivered(), without.ordersDelivered());
}

TEST(Batching, SameSeedSameRun) {
    Config config = batchingConfig(4);
    config.breakdowns = true;
    config.stepsBetweenBreakdowns = 300;
    Simulation a = test::makeWarehouseSim(test::spreadOutShop(), config);
    Simulation b = test::makeWarehouseSim(test::spreadOutShop(), config);
    run(a, 3000);
    run(b, 3000);
    EXPECT_EQ(deliveries(a.log()), deliveries(b.log()));
}

// Nothing is lost when a robot breaks with several orders on board, or is taken away.
TEST(Batching, ABrokenOrRemovedRobotGivesBackAllItsOrders) {
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), batchingConfig());
    const auto loaded = [&] {
        return std::find_if(sim.agents().begin(), sim.agents().end(),
                            [](const Agent& robot) { return robot.onBoard.size() >= 2; });
    };
    for (int i = 0; i < 2000 && loaded() == sim.agents().end(); ++i) {
        sim.step();
    }
    ASSERT_NE(loaded(), sim.agents().end());
    const Agent before = *loaded();
    sim.breakRobot(before.id);
    for (const int id : before.onBoard) {
        const auto order = std::find_if(sim.orders().begin(), sim.orders().end(),
                                        [id](const Order& o) { return o.id == id; });
        ASSERT_NE(order, sim.orders().end());
        EXPECT_EQ(order->status, OrderStatus::Waiting);
    }
    sim.setRobotCount(3);
    run(sim, 1000);

    // Every order that isn't delivered is still there, and belongs to exactly one robot or to none.
    std::map<int, int> robotsWith;
    for (const Agent& robot : sim.agents()) {
        for (const int id : robot.onBoard) {
            ++robotsWith[id];
        }
        if (robot.state == AgentState::ToPickup) {
            ++robotsWith[robot.orderId];
        }
    }
    int created = 0;
    for (const Event& e : sim.log().events()) {
        created += e.type == EventType::OrderCreated ? 1 : 0;
    }
    EXPECT_EQ(created, sim.ordersDelivered() + static_cast<int>(sim.orders().size()));
    for (const Order& order : sim.orders()) {
        EXPECT_EQ(robotsWith[order.id], order.status == OrderStatus::Waiting ? 0 : 1);
    }
}

TEST(Batching, SwitchedOffDuringATripEveryRobotStillFinishes) {
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), batchingConfig(4));
    run(sim, 1000);
    sim.setBatching(false);
    run(sim, 300);  // more than enough for the trips that were going on
    const std::uint64_t from = sim.tick();
    run(sim, 1000);
    int delivered = 0;
    for (const auto& [trip, orders] : tripSizes(sim.log())) {
        if (trip.first > from) {
            EXPECT_EQ(orders, 1);
            ++delivered;
        }
    }
    EXPECT_GT(delivered, 0);
}

// The timeline must count robots with an order, not orders, and agree with the run's totals.
TEST(Batching, TheTimelineCountsBusyRobotsAndTrips) {
    Config config = batchingConfig(4);
    config.breakdowns = true;
    config.stepsBetweenBreakdowns = 300;
    config.timelineWindowSeconds = 600;  // the last point covers the whole run
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
    RunTimeline timeline(config);
    std::uint64_t busy = 0;
    for (int i = 0; i < 3000; ++i) {
        sim.step();
        for (const Agent& robot : sim.agents()) {
            busy += robot.orderId != -1 ? 1 : 0;
        }
    }
    const RunStats stats = summarize(sim.log(), sim.tick(), 5, 300);
    sim.step();  // so tick 3000 is final
    timeline.update(sim.log(), sim.tick());
    EXPECT_DOUBLE_EQ(timeline.busyShare(), static_cast<double>(busy) / (3000.0 * 10));
    const TimelinePoint& last = timeline.points().back();
    EXPECT_GT(stats.ordersPerTrip, 1.5);
    EXPECT_NEAR(last.ordersPerTrip, stats.ordersPerTrip, 1e-9);
    EXPECT_NEAR(last.pickupWaitSeconds, stats.meanPickupWaitSeconds, 1e-9);
    EXPECT_NEAR(last.waitSeconds, stats.meanWaitSeconds, 1e-9);
    EXPECT_LT(stats.meanPickupWaitSeconds, stats.meanWaitSeconds);
}

// 5 ticks a second. One robot brings orders 0 and 1 together; order 1 was picked up twice, because
// its first robot broke down. Another robot delivers order 2 in the same tick: a trip of its own.
TEST(Batching, StatsCountTripsAndTheWaitUntilPickup) {
    EventLog log;
    const auto add = [&](std::uint64_t tick, EventType type, int order, int robot = -1) {
        log.add({tick, type, order, robot, {}, 0});
    };
    for (int order = 0; order < 3; ++order) {
        add(0, EventType::OrderCreated, order);
    }
    add(5, EventType::PickedUp, 1, 7);
    add(10, EventType::PickedUp, 0, 1);
    add(10, EventType::PickedUp, 2, 2);
    add(25, EventType::PickedUp, 1, 1);
    add(50, EventType::Delivered, 0, 1);
    add(50, EventType::Delivered, 1, 1);
    add(50, EventType::Delivered, 2, 2);
    const RunStats stats = summarize(log, 100, 5, 1000);
    EXPECT_DOUBLE_EQ(stats.ordersPerTrip, 1.5);
    EXPECT_DOUBLE_EQ(stats.meanPickupWaitSeconds, 3);  // 2 s, 5 s and 2 s
    EXPECT_DOUBLE_EQ(stats.meanWaitSeconds, 10);
}

}  // namespace
}  // namespace ff
