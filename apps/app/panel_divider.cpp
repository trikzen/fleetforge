#include "apps/app/panel_divider.hpp"

#include <cmath>

#include "render/screen_scale.hpp"

namespace ff {

namespace {

constexpr float kReach = 6;  // this far on both sides of the line still counts as on it
constexpr double kDoubleClick = 0.4;  // seconds
constexpr float kSameSpot = 4;

}  // namespace

void PanelDivider::handleMouse(float now, float windowWidth, float height, float topBar) {
    const Vector2 mouse = mousePosition();
    const float line = windowWidth - now;
    const bool pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool held = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (dragging_ && !held) {
        dragging_ = false;
    }
    // With the button down since before, the mouse is busy with something else, such as a slider.
    const bool busy = (held && !pressed) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ||
                      IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    hovered_ = !busy && std::abs(mouse.x - line) <= kReach && mouse.y > topBar && mouse.y < height;
    if (hovered_ && pressed) {
        const bool again = pressedTime_ >= 0 && GetTime() - pressedTime_ < kDoubleClick &&
                           std::abs(mouse.x - pressedX_) < kSameSpot;
        if (again) {
            wanted_.reset();
            pressedTime_ = -1;  // a third click is a new first one
            return;
        }
        dragging_ = true;
        grabbedAt_ = mouse.x - line;
        pressedX_ = mouse.x;
        pressedTime_ = GetTime();
    }
    // A click with an unsteady hand is not a drag yet.
    if (dragging_ && (pressedTime_ < 0 || std::abs(mouse.x - pressedX_) >= kSameSpot)) {
        pressedTime_ = -1;
        wanted_ = windowWidth - (mouse.x - grabbedAt_);
    }
}

float PanelDivider::width(float usual, const PanelLimits& limits) const {
    return wanted_ ? limitPanel(*wanted_, limits) : usual;
}

void PanelDivider::draw(Rectangle panel, const Theme& theme) const {
    const Color colour = active() ? theme.accent : theme.textMuted;
    if (active()) {
        DrawRectangleRec({panel.x - 1, panel.y, 3, panel.height}, colour);
    }
    // A small handle in the middle shows that it can be moved.
    constexpr float kHeight = 44;
    DrawRectangleRounded({panel.x - 2, panel.y + (panel.height - kHeight) / 2, 5, kHeight}, 1, 6,
                         colour);
}

}  // namespace ff
