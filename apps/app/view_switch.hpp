#pragma once

#include "apps/app/control_panel.hpp"
#include "apps/app/widgets.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The buttons that lie on the map, at its top right: 2D or 3D, and in 3D the three cameras.
class ViewSwitch {
public:
    // Edits the settings. Returns true if the whole map should come back in view: a click on Free
    // while it is chosen already. While `blocked`, nothing reacts to the mouse.
    bool draw(Rectangle mapArea, const Theme& theme, Settings& settings, bool blocked);

    // Whether a point is on the buttons, so a click there doesn't also reach the map under them.
    static bool covers(Vector2 point, Rectangle mapArea, const Settings& settings);

    // Shown under the buttons until 3D is tried again: 3D didn't start here.
    void setFailed(bool failed) { failed_ = failed; }

private:
    Widgets widgets_;
    bool failed_ = false;
};

}  // namespace ff
