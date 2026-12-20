#pragma once

#include "engine/simulation.hpp"

namespace ff {

// Draws the simulation as plain rectangles. The simulation is passed as const,
// so a renderer can look at it but can't change it.
class Renderer2D {
public:
    void draw(const Simulation& sim) const;
};

}  // namespace ff
