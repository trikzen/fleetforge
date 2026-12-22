#pragma once

#include "render/renderer.hpp"

namespace ff {

// Draws the simulation as flat squares and circles, in the colours of its theme.
class Renderer2D : public Renderer {
public:
    using Renderer::Renderer;  // take over the base class constructor instead of repeating it

    void draw(const Simulation& sim, float alpha, Rectangle area) const override;

private:
    Color colourOf(Cell cell) const;
};

}  // namespace ff
