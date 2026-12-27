#include <gtest/gtest.h>

#include <algorithm>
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
                ASSERT_FALSE(robots[i].current == robots[j].previous &&
                             robots[j].current == robots[i].previous)
                    << "swapped places at tick " << tick;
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

// The base of every fair comparison (v1.3): on the same map, seed and order rate, every
// strategy and both pathfinding methods get exactly the same orders, at the same ticks and
// on the same shelves. Random breakdowns are on too, so the fleet uses its own random numbers
// in every way it can; a rush hour at a fixed tick checks the rush button as well.
TEST(Simulation, EveryStrategyAndPathfindingMethodGetsTheSameOrders) {
    struct Created {
        std::uint64_t tick;
        int orderId;
        GridPos shelf;
        bool operator==(const Created&) const = default;
    };
    const auto ordersOf = [](StrategyKind strategy, PathfindingKind pathfinding, bool popular) {
        Config config = test::testConfig();
        config.strategy = strategy;
        config.pathfinding = pathfinding;
        config.popularShelves = popular;
        config.ordersPerMinute = 120;  // more than the shop can handle, so shelves get busy
        config.breakdowns = true;
        config.stepsBetweenBreakdowns = 50;
        config.repairTicks = 40;
        Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
        for (int tick = 0; tick < 3000; ++tick) {
            if (tick == 1000) {
                sim.rushHour(20);
            }
            sim.step();
        }
        std::vector<Created> created;
        for (const Event& e : sim.log().events()) {
            if (e.type == EventType::OrderCreated) {
                created.push_back({e.tick, e.orderId, e.where});
            }
        }
        return created;
    };

    for (const bool popular : {false, true}) {  // popular shelves (v1.3 step 5) too
        const std::vector<Created> first =
            ordersOf(StrategyKind::NearestRobot, PathfindingKind::PlainAStar, popular);
        ASSERT_GT(first.size(), 100u);
        for (const StrategyKind strategy : kAllStrategies) {
            for (const PathfindingKind pathfinding :
                 {PathfindingKind::PlainAStar, PathfindingKind::Cooperative}) {
                EXPECT_TRUE(ordersOf(strategy, pathfinding, popular) == first)
                    << "strategy " << static_cast<int>(strategy) << ", pathfinding "
                    << static_cast<int>(pathfinding) << ", popular " << popular;
            }
        }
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
// The app puts a new simulation in the place of the old one when you pick or paint another map. The
// packing stations the old one remembered must go with it.
TEST(Simulation, ANewMapForgetsTheOldPackingStations) {
    Map moved = test::smallShop();  // the packing row at the top instead of at the bottom
    for (int x = 1; x <= 8; ++x) {
        moved.set(x, 7, Cell::Floor);
        moved.set(x, 1, Cell::DropOff);
    }
    moved.set(3, 3, Cell::Shelf);
    Config config = test::testConfig();
    config.pathfinding = PathfindingKind::PlainAStar;
    config.robotCount = 4;
    Simulation sim = test::makeWarehouseSim(test::smallShop(), config);
    for (int i = 0; i < 500; ++i) {
        sim.step();
    }
    sim = test::makeWarehouseSim(moved, config);
    for (int i = 0; i < 2000; ++i) {
        sim.step();
    }
    EXPECT_GT(sim.ordersDelivered(), 0);
    for (const Event& event : sim.log().events()) {
        if (event.type == EventType::Delivered) {
            EXPECT_EQ(event.where.y, 1);
        }
    }
}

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

// The app lowers the robot count to this before switching maps, so it must be exactly where
// the constructor stops: that many robots fit, one more throws.
TEST(Simulation, RoomForRobotsIsWhereTheConstructorStops) {
    const WarehouseScenario warehouse;
    const int room = Simulation::roomForRobots(kShop, warehouse);
    EXPECT_GT(room, 0);
    Config fits = test::testConfig();
    fits.robotCount = room;
    EXPECT_EQ(test::makeWarehouseSim(kShop, fits).agents().size(), static_cast<std::size_t>(room));
    Config oneMore = fits;
    oneMore.robotCount = room + 1;
    EXPECT_THROW(test::makeWarehouseSim(kShop, oneMore), std::runtime_error);
}

// --- Live controls (v1.1) ---

int countEvents(const Simulation& sim, EventType type) {
    const auto& events = sim.log().events();
    return static_cast<int>(std::count_if(events.begin(), events.end(),
                                          [type](const Event& e) { return e.type == type; }));
}

void run(Simulation& sim, int ticks) {
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
}

TEST(LiveControls, OrderRateChangesMidRun) {
    Config config = test::testConfig();
    config.robotCount = 0;
    config.ordersPerMinute = 0;
    Simulation sim = test::makeWarehouseSim(kShop, config);
    run(sim, 25);
    EXPECT_EQ(sim.orders().size(), 0u);
    sim.setOrdersPerMinute(60);
    run(sim, 25);  // 5 seconds at one per second
    EXPECT_EQ(sim.orders().size(), 5u);
}

TEST(LiveControls, RobotCountGoesUpAndDownWithoutLosingOrders) {
    Simulation sim = test::makeWarehouseSim(kShop);
    sim.rushHour(16);
    run(sim, 6);  // every robot is busy now
    const std::size_t open = sim.orders().size();
    sim.setRobotCount(2);
    ASSERT_EQ(sim.agents().size(), 2u);
    EXPECT_EQ(sim.orders().size(), open);
    for (const Order& order : sim.orders()) {
        EXPECT_LT(order.agentId, 2);  // no order waits for a robot that is gone
    }
    sim.setRobotCount(12);
    ASSERT_EQ(sim.agents().size(), 12u);
    for (std::size_t i = 0; i < 12; ++i) {
        EXPECT_EQ(sim.agents()[i].id, static_cast<int>(i));
        for (std::size_t j = i + 1; j < 12; ++j) {
            EXPECT_NE(sim.agents()[i].current, sim.agents()[j].current);
        }
    }
    sim.setRobotCount(1000);  // more than fit: fills the free cells and stops
    EXPECT_LT(sim.agents().size(), 1000u);
    run(sim, 10);
}

TEST(LiveControls, RushHourCreatesEveryOrderEvenOnASmallMap) {
    Config config = test::testConfig();
    config.ordersPerMinute = 0;
    Simulation sim = test::makeWarehouseSim(kShop, config);  // only 8 shelf cells
    sim.rushHour(100);
    EXPECT_EQ(sim.orders().size(), 100u);
    run(sim, 6000);
    EXPECT_EQ(sim.ordersDelivered(), 100);
}

TEST(LiveControls, BrokenRobotStopsAndItsOrderGoesToAnother) {
    Config config = test::testConfig();
    config.repairTicks = 100000;  // no repair by itself during the test
    Simulation sim = test::makeWarehouseSim(kShop, config);
    int id = -1;
    for (int i = 0; i < 1000 && id == -1; ++i) {  // until a robot is carrying an order
        sim.step();
        for (const Agent& agent : sim.agents()) {
            if (agent.isCarrying()) {
                id = agent.id;
            }
        }
    }
    ASSERT_NE(id, -1);
    const int orderId = sim.agents()[id].orderId;
    const GridPos where = sim.agents()[id].current;
    sim.breakRobot(id);
    for (int i = 0; i < 1500; ++i) {
        sim.step();
        ASSERT_EQ(sim.agents()[id].current, where);
        ASSERT_EQ(sim.agents()[id].state, AgentState::Broken);
    }
    const auto& events = sim.log().events();
    EXPECT_TRUE(std::any_of(events.begin(), events.end(), [&](const Event& e) {
        return e.type == EventType::Delivered && e.orderId == orderId && e.agentId != id;
    }));

    sim.repairRobot(id);
    EXPECT_EQ(sim.agents()[id].state, AgentState::Idle);
    EXPECT_EQ(countEvents(sim, EventType::RobotBroken), 1);
    EXPECT_EQ(countEvents(sim, EventType::RobotRepaired), 1);
}

// A robot cut off from the packing stations must keep its order and wait for the repair,
// not count as delivered where it stands because its old route is finished.
TEST(LiveControls, NoDeliveryWhileABrokenRobotCutsOffThePacking) {
    Config config = test::testConfig();
    config.robotCount = 2;
    config.ordersPerMinute = 0;
    // One corridor: the robot nearer the packing stations breaks down and plugs it.
    Simulation sim = test::makeWarehouseSim(test::makeMap({"S....PP"}), config);
    const int right = sim.agents()[0].current.x > sim.agents()[1].current.x ? 0 : 1;
    sim.breakRobot(right);
    sim.rushHour(1);
    run(sim, 100);
    EXPECT_EQ(countEvents(sim, EventType::PickedUp), 1);
    EXPECT_EQ(sim.ordersDelivered(), 0);
    sim.repairRobot(right);
    run(sim, 100);
    EXPECT_EQ(sim.ordersDelivered(), 1);
}

TEST(LiveControls, SameControlsGiveTheSameRun) {
    const auto play = [] {
        Simulation sim = test::makeWarehouseSim(kShop);
        run(sim, 100);
        sim.rushHour(30);
        run(sim, 100);
        sim.breakRandomRobot();
        run(sim, 100);
        sim.setRobotCount(14);
        sim.setOrdersPerMinute(80);
        run(sim, 1700);
        return sim;
    };
    const Simulation a = play();
    const Simulation b = play();
    EXPECT_EQ(a.ordersDelivered(), b.ordersDelivered());
    ASSERT_EQ(a.agents().size(), b.agents().size());
    for (std::size_t i = 0; i < a.agents().size(); ++i) {
        EXPECT_EQ(a.agents()[i].current, b.agents()[i].current);
    }
}

}  // namespace
}  // namespace ff
