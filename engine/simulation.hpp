#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "engine/agent.hpp"
#include "engine/config.hpp"
#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// The whole simulated world. It knows nothing about windows or drawing.
class Simulation {
public:
    // Throws std::runtime_error if the map has no cell a robot can stand on.
    Simulation(Map map, const Config& config);

    void step();  // advance the world by exactly one tick

    const Map& map() const { return map_; }
    const std::vector<Agent>& agents() const { return agents_; }
    std::uint64_t tick() const { return tick_; }

private:
    GridPos randomWalkableCell();
    void chooseNewTarget(Agent& agent);

    Map map_;
    std::vector<GridPos> walkableCells_;  // every cell a robot can stand on
    std::vector<Agent> agents_;
    std::mt19937 rng_;  // the one random number generator, seeded from the config
    std::uint64_t tick_ = 0;
};

}  // namespace ff
