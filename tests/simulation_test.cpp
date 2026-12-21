#include <gtest/gtest.h>

#include <cstdlib>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

const Map kShop = test::makeMap({"##########",
                                 "#..S..S..#",
                                 "#..S..S..#",
                                 "#........#",
                                 "#..S..S..#",
                                 "#..S..S..#",
                                 "#........#",
                                 "#PPPPPPPP#",
                                 "##########"});

TEST(Simulation, RobotsMoveAtMostOneCellPerTickAndNeverShareACell) {
    Simulation sim(kShop, Config{});
    for (int tick = 0; tick < 2000; ++tick) {
        sim.step();
        const auto& robots = sim.agents();
        for (std::size_t i = 0; i < robots.size(); ++i) {
            EXPECT_TRUE(sim.map().isWalkable(robots[i].current));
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
    Config config;
    config.ordersPerMinute = 60;  // one per simulated second
    config.ticksPerSecond = 5;
    config.robotCount = 0;        // no robots, so nothing gets delivered
    Simulation sim(kShop, config);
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
    Simulation sim(kShop, Config{});
    for (int i = 0; i < 1500; ++i) {  // 5 simulated minutes, about 100 orders
        sim.step();
    }
    EXPECT_GT(sim.ordersDelivered(), 80);
}

TEST(Simulation, SameSeedGivesSameRun) {
    Simulation a(kShop, Config{});
    Simulation b(kShop, Config{});
    for (int tick = 0; tick < 1000; ++tick) {
        a.step();
        b.step();
        for (std::size_t i = 0; i < a.agents().size(); ++i) {
            ASSERT_EQ(a.agents()[i].current, b.agents()[i].current) << "tick " << tick;
        }
    }
    EXPECT_EQ(a.ordersDelivered(), b.ordersDelivered());
}

TEST(Simulation, RejectsMapsItCannotRun) {
    EXPECT_THROW(Simulation(test::makeMap({"#....P#"}), Config{}), std::runtime_error);  // no shelf
    EXPECT_THROW(Simulation(test::makeMap({"#..S..#"}), Config{}), std::runtime_error);  // no packing
    Config tooMany;
    tooMany.robotCount = 50;
    EXPECT_THROW(Simulation(kShop, tooMany), std::runtime_error);  // not enough floor
}

}  // namespace
}  // namespace ff
