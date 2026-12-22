#include <gtest/gtest.h>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Orders come all at once, and nothing after that. Returns how many got delivered.
int deliveredAfterRush(const Map& map, std::uint32_t seed, int robots, int orders, int ticks) {
    Config config = test::testConfig();
    config.seed = seed;
    config.robotCount = robots;
    config.ordersPerMinute = 0;
    Simulation sim = test::makeWarehouseSim(map, config);
    sim.rushHour(orders);
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
    return sim.ordersDelivered();
}

// After a rush, idle robots fill the packing row. Boxed in by each other they couldn't step
// aside, so the last robots never got to deliver (DEVLOG.md #3).
TEST(YieldRule, ParkedRobotsShuffleUpForTheLastDeliveries) {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        EXPECT_EQ(deliveredAfterRush(test::smallShop(), seed, 10, 100, 6000), 100)
            << "seed " << seed;
    }
}

// A robot that backed out of a doorway used to slip straight back in ahead of the robot it
// made room for, forever (DEVLOG.md #3).
TEST(YieldRule, ADoorwayDoesNotFreezeTheFleet) {
    const Map doorway = test::makeMap({"###########",  //
                                       "#..S...S..#",  //
                                       "#..S...S..#",  //
                                       "#.........#",  //
                                       "#####.#####",  //
                                       "#.........#",  //
                                       "#PPPPPPPPP#",  //
                                       "###########"});
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        EXPECT_EQ(deliveredAfterRush(doorway, seed, 6, 50, 6000), 50) << "seed " << seed;
    }
}

}  // namespace
}  // namespace ff
