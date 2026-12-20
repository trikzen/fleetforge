#include "engine/simulation.hpp"

#include <utility>

namespace ff {

Simulation::Simulation(Map map) : map_(std::move(map)) {}

void Simulation::step() {
    ++tick_;  // robots and orders will be updated here from v0.2 onwards
}

}  // namespace ff
