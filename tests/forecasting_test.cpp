#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <tuple>
#include <vector>

#include "engine/simulation.hpp"
#include "estimation/kalman.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// With no idea at the start (huge variance), the first reading is taken almost as it is.
TEST(Kalman1D, FirstReadingWinsWhenUnsure) {
    Kalman1D filter(0, 1e6, 0.01, 1);
    filter.predict();
    filter.update(8);
    EXPECT_NEAR(filter.estimate(), 8, 0.001);
    EXPECT_LT(filter.variance(), 1.0);
}

// Hand calculation: variance 1, measurement noise 1, so the gain is 1/2: halfway to the reading.
TEST(Kalman1D, GainByHand) {
    Kalman1D filter(2, 1, 0, 1);
    filter.update(6);
    EXPECT_DOUBLE_EQ(filter.estimate(), 4);
    EXPECT_DOUBLE_EQ(filter.variance(), 0.5);
}

// Noisy readings around 5: the estimate settles near 5 and moves much less than the readings.
TEST(Kalman1D, SmoothsNoise) {
    Kalman1D filter(0, 100, 0.01, 4);
    double biggestJump = 0;
    double last = 0;
    for (int i = 0; i < 200; ++i) {
        filter.predict();
        filter.update(i % 2 == 0 ? 2.0 : 8.0);  // jumps by 6 every time
        if (i > 20) {
            biggestJump = std::max(biggestJump, std::abs(filter.estimate() - last));
        }
        last = filter.estimate();
    }
    EXPECT_NEAR(filter.estimate(), 5, 0.6);
    EXPECT_LT(biggestJump, 1.0);
}

Simulation run(Config config, int ticks) {
    Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
    return sim;
}

std::vector<std::tuple<std::uint64_t, EventType, int, int, int, int>> logOf(const Simulation& sim) {
    std::vector<std::tuple<std::uint64_t, EventType, int, int, int, int>> out;
    for (const Event& e : sim.log().events()) {
        out.emplace_back(e.tick, e.type, e.orderId, e.agentId, e.where.x, e.where.y);
    }
    return out;
}

// The estimates are kept always: popular shelves get the highest ones, and all of them together
// come close to the real order rate.
TEST(Forecasting, EstimatesFollowDemand) {
    Config config = test::testConfig();
    config.ordersPerMinute = 120;
    config.popularShelves = true;
    const Simulation sim = run(config, 6000);  // 20 simulated minutes
    double total = 0;
    GridPos top{}, bottom{};
    int lowestRank = 0;
    for (int y = 0; y < sim.map().height(); ++y) {
        for (int x = 0; x < sim.map().width(); ++x) {
            total += sim.forecastFor({x, y});
            const int rank = sim.popularityRank({x, y});
            if (rank == 1) top = {x, y};
            if (rank > lowestRank) {
                lowestRank = rank;
                bottom = {x, y};
            }
        }
    }
    EXPECT_NEAR(total, 120, 30);
    EXPECT_GT(sim.forecastFor(top), 5 * sim.forecastFor(bottom) + 1);
    EXPECT_EQ(sim.forecastFor({0, 0}), 0);  // a wall
}

// Off, no robot is sent anywhere, and the filter settings change nothing.
TEST(Forecasting, OffChangesNothing) {
    Config config = test::testConfig();
    config.ordersPerMinute = 30;
    Config other = config;
    other.forecastProcessNoise = 3;
    other.forecastCountNoise = 0.1;
    other.forecastWindowSeconds = 7;
    const Simulation a = run(config, 3000);
    const Simulation b = run(other, 3000);
    EXPECT_EQ(logOf(a), logOf(b));
    for (const Event& e : a.log().events()) {
        EXPECT_NE(e.type, EventType::RobotParked);
    }
}

// On, with few orders: idle robots go and wait next to busy shelves, and orders get picked up
// sooner. The orders themselves stay the same.
TEST(Forecasting, IdleRobotsWaitAtBusyShelves) {
    for (const PathfindingKind kind : {PathfindingKind::Cooperative, PathfindingKind::PlainAStar}) {
        Config config = test::testConfig();
        config.ordersPerMinute = 20;
        config.popularShelves = true;
        config.pathfinding = kind;
        Config on = config;
        on.forecasting = true;
        const Simulation a = run(config, 6000);
        const Simulation b = run(on, 6000);

        int parkedNextToShelf = 0;
        for (const Agent& agent : b.agents()) {
            if (agent.parking && std::abs(agent.current.x - agent.parkShelf.x) +
                                         std::abs(agent.current.y - agent.parkShelf.y) == 1) {
                ++parkedNextToShelf;
            }
        }
        EXPECT_GT(parkedNextToShelf, 0);

        std::vector<std::pair<std::uint64_t, GridPos>> ordersA, ordersB;
        std::uint64_t pickupTicksA = 0, pickupTicksB = 0;
        std::vector<std::uint64_t> createdA, createdB;
        for (const Event& e : a.log().events()) {
            if (e.type == EventType::OrderCreated) {
                ordersA.push_back({e.tick, e.where});
                createdA.push_back(e.tick);
            }
            if (e.type == EventType::PickedUp) pickupTicksA += e.tick - createdA[e.orderId];
        }
        for (const Event& e : b.log().events()) {
            if (e.type == EventType::OrderCreated) {
                ordersB.push_back({e.tick, e.where});
                createdB.push_back(e.tick);
            }
            if (e.type == EventType::PickedUp) pickupTicksB += e.tick - createdB[e.orderId];
        }
        EXPECT_EQ(ordersA, ordersB);
        EXPECT_LT(pickupTicksB, pickupTicksA);  // less time from order to pickup, in total
    }
}

TEST(Forecasting, SwitchingOffSendsNobodyAndIsLogged) {
    Config config = test::testConfig();
    config.ordersPerMinute = 20;
    config.forecasting = true;
    Simulation sim = run(config, 3000);
    sim.setForecasting(false);
    for (const Agent& agent : sim.agents()) {
        EXPECT_FALSE(agent.parking);
    }
    EXPECT_EQ(sim.log().events().back().type, EventType::ForecastingSwitched);
    EXPECT_EQ(sim.log().events().back().value, 0);
}

}  // namespace
}  // namespace ff
