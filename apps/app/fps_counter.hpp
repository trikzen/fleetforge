#pragma once

#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// How many frames per second the window really shows, at the top left of the 3D view.
class FpsCounter {
public:
    // Once per frame. `area`: the view it lies on, in layout pixels.
    void draw(Rectangle area, const Theme& theme);

private:
    double started_ = -1;  // when the frames were counted from
    double lastFrame_ = -1;
    int frames_ = 0;
    int shown_ = 0;  // 0: not known yet
};

}  // namespace ff
