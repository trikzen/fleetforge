#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace ff {

enum class StrategyKind { NearestRobot, Auction };

// Every setting lives here, so there are no magic numbers in the code.
struct Config {
    // Simulation
    std::string mapPath = "maps/big_warehouse.txt";  // relative to where you run the app
    std::uint32_t seed = 42;       // one seed for all randomness: same seed, same run
    int robotCount = 10;
    double ordersPerMinute = 50;   // in simulated minutes
    StrategyKind strategy = StrategyKind::Auction;  // who gets each order; S key switches
    double congestionPenalty = 2;  // auction: extra cost (in steps) per robot met on the route
    int replanAfterBlockedTicks = 3;  // a stuck robot looks for a way round other robots
    double ticksPerSecond = 5;     // simulation speed at 1x, independent of frame rate
    std::array<int, 3> speeds = {1, 5, 20};  // keys 1, 2, 3 pick one of these

    // Window
    int windowWidth = 1000;
    int windowHeight = 800;
    int targetFps = 60;
    double maxFrameSeconds = 0.25; // longest pause the simulation tries to catch up on
};

}  // namespace ff
