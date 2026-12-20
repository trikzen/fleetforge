#pragma once

#include <cstdint>

#include "engine/map.hpp"

namespace ff {

// The whole simulated world. It knows nothing about windows or drawing.
class Simulation {
public:
    explicit Simulation(Map map);

    void step();  // advance the world by exactly one tick

    const Map& map() const { return map_; }
    std::uint64_t tick() const { return tick_; }

private:
    Map map_;
    std::uint64_t tick_ = 0;
};

}  // namespace ff
