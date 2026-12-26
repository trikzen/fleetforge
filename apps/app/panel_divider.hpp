#pragma once

#include <optional>

#include "apps/app/ui_layout.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The line between the simulation and the cards. Drag it to make one of them bigger, double click it
// to go back to the width the app chose.
class PanelDivider {
public:
    // Before anything else looks at the mouse. `now`: how wide the panel is on the screen.
    void handleMouse(float now, float windowWidth, float height, float topBar);

    // The panel's width, if the app would choose `usual`.
    float width(float usual, const PanelLimits& limits) const;

    // The mouse is on the line or drags it: then it does nothing else.
    bool active() const { return hovered_ || dragging_; }

    // Over the edge of the panel. `panel` is where the cards are.
    void draw(Rectangle panel, const Theme& theme) const;

private:
    std::optional<float> wanted_;  // none: as wide as the app chooses
    bool hovered_ = false;
    bool dragging_ = false;
    float grabbedAt_ = 0;  // how far from the line, so it doesn't jump to the mouse
    float pressedX_ = 0;
    double pressedTime_ = -1;  // of the last click, for a double one
};

}  // namespace ff
