#pragma once

#include "apps/app/scroll_area.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The card under the "?" button: what this is, the shortcuts, and what to try. In a low window it is
// wider, with two columns, and in a very low one it scrolls.
class HelpCard {
public:
    // `button` is where that button is, `window` the size of the window. Returns true if the card was
    // closed, by a click anywhere outside it.
    bool draw(Rectangle button, Vector2 window, const Theme& theme);

private:
    ScrollArea scroll_;
};

}  // namespace ff
