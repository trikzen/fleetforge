#pragma once

#include "raylib.h"
#include "render/text.hpp"
#include "render/theme.hpp"

namespace ff {

// The FleetForge name, with the realistic robot, seen from above, as the "o" of Forge. This is the
// only place that knows what it looks like. `style` picks the size: Logo or BigTitle, the two in the
// Bold weight. `at` is the top left, as for drawText(). It is as wide as the plain name.
void drawLogo(Vector2 at, TextStyle style, const Theme& theme);
Vector2 measureLogo(TextStyle style);

}  // namespace ff
