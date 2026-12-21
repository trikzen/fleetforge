#pragma once

#include <cstdint>
#include <string>

namespace ff {

// Every setting lives here, so there are no magic numbers in the code.
struct Config {
    // Simulation
    std::string mapPath = "maps/big_warehouse.txt";  // relative to where you run the app
    std::uint32_t seed = 42;       // one seed for all randomness: same seed, same run
    int robotCount = 10;
    double ordersPerMinute = 20;   // in simulated minutes
    int replanAfterBlockedTicks = 3;  // a stuck robot looks for a way round other robots
    double ticksPerSecond = 5;     // simulation speed, independent of frame rate

    // Window
    int windowWidth = 1000;
    int windowHeight = 800;
    int targetFps = 60;
    double maxFrameSeconds = 0.25; // longest pause the simulation tries to catch up on
};

}  // namespace ff
