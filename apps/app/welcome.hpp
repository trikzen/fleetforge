#pragma once

#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff {

// The smallest window it fits in, in layout pixels.
constexpr Vector2 kWelcomeSize = {1280, 690};

struct WelcomeClicks {
    bool warehouse = false;    // the Warehouse card was clicked
    bool overButton = false;   // the mouse is on something you can click
};

// The first screen: the name, and a card for each scenario. Fills the window, `size` in layout
// pixels. Drones is only announced: that card does nothing yet.
WelcomeClicks drawWelcome(Vector2 size, const Theme& theme, const Renderer& renderer);

}  // namespace ff
