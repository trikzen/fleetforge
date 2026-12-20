#pragma once

#include "engine/simulation.hpp"

namespace ff {

// Draws the simulation as plain rectangles. The simulation is passed as const,
// so a renderer can look at it but can't change it.
class Renderer2D {
public:
    // alpha is how far through the current tick we are, from 0 to 1.
    // Robots are drawn that far between their previous and current cell.
    void draw(const Simulation& sim, float alpha) const;
};

}  // namespace ff
