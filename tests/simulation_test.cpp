#include <gtest/gtest.h>

#include <cstdlib>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

const Map kShop = test::smallShop();

TEST(Simulation, RobotsMoveAtMostOneCellPerTickAndNeverShareACell) {
    Simulation sim = test::makeWarehouseSim(kShop);
    for (int tick = 0; tick < 2000; ++tick) {
        sim.step();
        const auto& robots = sim.agents();
        for (std::size_t i = 0; i < robots.size(); ++i) {
            EXPECT_TRUE(sim.scenario().canEnter(sim.map(), robots[i].current));
            EXPECT_LE(std::abs(robots[i].current.x - robots[i].previous.x) +
                          std::abs(robots[i].current.y - robots[i].previous.y),
                      1);
            for (std::size_t j = i + 1; j < robots.size(); ++j) {
                ASSERT_NE(robots[i].current, robots[j].current) << "tick " << tick;
            }
        }
    }
}

TEST(Simulation, OrdersAppearOnShelvesAtTheConfiguredRate) {
    Config config = test::testConfig();
    config.ordersPerMinute = 60;  // one per simulated second
    config.ticksPerSecond = 5;
    config.robotCount = 0;        // no robots, so nothing gets delivered
    Simulation sim = test::makeWarehouseSim(kShop, config);
    for (int i = 0; i < 25; ++i) {
        sim.step();
    }
    ASSERT_EQ(sim.orders().size(), 5u);  // 25 ticks = 5 seconds
    for (const Order& order : sim.orders()) {
        EXPECT_EQ(sim.map().at(order.shelf.x, order.shelf.y), Cell::Shelf);
        EXPECT_EQ(order.status, OrderStatus::Waiting);
    }
}

TEST(Simulation, RobotsDeliverOrders) {
    Simulation sim = test::makeWarehouseSim(kShop);
    for (int i = 0; i < 1500; ++i) {  // 5 simulated minutes, about 100 orders
        sim.step();
    }
    EXPECT_GT(sim.ordersDelivered(), 80);
}

TEST(Simulation, SameSeedGivesSameRun) {
    Simulation a = test::makeWarehouseSim(kShop);
    Simulation b = test::makeWarehouseSim(kShop);
    for (int tick = 0; tick < 1000; ++tick) {
        a.step();
        b.step();
        for (std::size_t i = 0; i < a.agents().size(); ++i) {
            ASSERT_EQ(a.agents()[i].current, b.agents()[i].current) << "tick " << tick;
        }
    }
    EXPECT_EQ(a.ordersDelivered(), b.ordersDelivered());
}

// Before the yield rule, these runs froze for good (DEVLOG.md #1): small shop seeds 1 and 7
// at 50 orders/min. Now orders must still be getting delivered at the end.
TEST(Simulation, BusyRunsDoNotFreeze) {
    for (const std::uint32_t seed : {1u, 7u}) {
        Config config = test::testConfig();
        config.seed = seed;
        config.ordersPerMinute = 50;
        Simulation sim = test::makeWarehouseSim(kShop, config);
        for (int i = 0; i < 12000; ++i) {  // 40 simulated minutes
            sim.step();
        }
        const int before = sim.ordersDelivered();
        for (int i = 0; i < 1500; ++i) {  // 5 more minutes
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered() - before, 200) << "seed " << seed;  // ~250 expected
    }
}

TEST(Simulation, RejectsMapsItCannotRun) {
    EXPECT_THROW(test::makeWarehouseSim(test::makeMap({"#....P#"})), std::runtime_error);  // no shelf
    EXPECT_THROW(test::makeWarehouseSim(test::makeMap({"#..S..#"})), std::runtime_error);  // no packing
    Config tooMany = test::testConfig();
    tooMany.robotCount = 50;
    EXPECT_THROW(test::makeWarehouseSim(kShop, tooMany), std::runtime_error);  // not enough floor
}

}  // namespace
}  // namespace ff
