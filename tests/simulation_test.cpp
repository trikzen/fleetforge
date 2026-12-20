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

TEST(Simulation, RobotMovesAtMostOneCellPerTickAndStaysOnFloor) {
    Simulation sim(kShop, Config{});
    for (int i = 0; i < 500; ++i) {
        sim.step();
        const Agent& robot = sim.agents().at(0);
        EXPECT_TRUE(sim.map().isWalkable(robot.current));
        EXPECT_LE(std::abs(robot.current.x - robot.previous.x) +
                      std::abs(robot.current.y - robot.previous.y),
                  1);
    }
}

TEST(Simulation, SameSeedGivesSameRun) {
    Simulation a(kShop, Config{});
    Simulation b(kShop, Config{});
    for (int i = 0; i < 500; ++i) {
        a.step();
        b.step();
        ASSERT_EQ(a.agents().at(0).current, b.agents().at(0).current) << "tick " << i;
    }
}

TEST(Simulation, MapWithNoFloorIsRejected) {
    EXPECT_THROW(Simulation(test::makeMap({"###"}), Config{}), std::runtime_error);
}

}  // namespace
}  // namespace ff
