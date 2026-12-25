#pragma once

#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff {

// The pictures on the cards of the welcome screen. They stand still, and nothing in them is
// simulated. Each fills `area` exactly.
void drawWarehousePicture(Rectangle area, const Renderer& renderer);  // in the look of the map
void drawDronesPicture(Rectangle area, const Theme& theme);

}  // namespace ff
