#pragma once

#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The card under the "?" button: what this is, the shortcuts, and what to try. `button` is where
// that button is. Returns true if it was closed, by a click anywhere outside the card.
bool drawHelpCard(Rectangle button, const Theme& theme);

}  // namespace ff
