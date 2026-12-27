#pragma once

#include "apps/app/control_panel.hpp"
#include "apps/app/map_buttons.hpp"
#include "apps/app/scroll_area.hpp"
#include "apps/app/widgets.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The buttons that lie on the map, at its top right: 2D or 3D, in 3D the three cameras, and the
// View menu with how the map looks. Where they go is worked out in map_buttons.
class ViewSwitch {
public:
    // Edits the settings. Returns true if the whole map should come back in view: a click on Free
    // while it is chosen already. While `blocked`, nothing reacts to the mouse.
    bool draw(Rectangle mapArea, const Theme& theme, Settings& settings, bool blocked);

    // Whether a point is on the buttons or the open menu, so a click there doesn't also reach the
    // map under them.
    bool covers(Vector2 point, Rectangle mapArea, const Settings& settings) const;

    // Shown under the buttons until 3D is tried again: 3D didn't start here.
    void setFailed(bool failed) { failed_ = failed; }

private:
    void drawMenuButton(Rectangle box);
    void drawMenu(Rectangle box, Settings& settings);
    void drawFailed(Rectangle mapArea, float top) const;

    Widgets widgets_;
    ScrollArea scroll_;  // for when the map is lower than the menu
    // Not in Settings: Reset must leave it alone, and the simulation has nothing to do with it.
    bool menuOpen_ = false;
    bool failed_ = false;
};

}  // namespace ff
