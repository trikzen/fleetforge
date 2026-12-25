#pragma once

#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// A part of the window whose contents can be higher than it is. If they fit it does nothing at all;
// if not, the mouse wheel or the bar on the right moves them, and what sticks out is cut off and
// can't be clicked.
//
//     const float up = scroll.begin(area, contentHeight);
//     ... draw everything `up` pixels higher ...
//     scroll.end(theme);
class ScrollArea {
public:
    float begin(Rectangle area, float contentHeight);
    void end(const Theme& theme);

private:
    Rectangle knob() const;

    Rectangle area_{};
    float contentHeight_ = 0;
    float up_ = 0;           // how far it is scrolled down
    bool scrolls_ = false;   // the contents don't fit, this frame
    bool dragging_ = false;  // the bar is held
    float grabbedAt_ = 0;    // where on the bar's knob
    bool hidMouse_ = false;
};

}  // namespace ff
