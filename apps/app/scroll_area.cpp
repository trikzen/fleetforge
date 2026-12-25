#include "apps/app/scroll_area.hpp"

#include <algorithm>

#include "render/screen_scale.hpp"

namespace ff {

namespace {

constexpr float kBarWidth = 8;
constexpr float kNotch = 60;  // one step of the mouse wheel

}  // namespace

Rectangle ScrollArea::knob() const {
    const float height = std::max(30.0f, area_.height * area_.height / contentHeight_);
    const float share = up_ / (contentHeight_ - area_.height);
    return {area_.x + area_.width - kBarWidth - 3, area_.y + share * (area_.height - height),
            kBarWidth, height};
}

float ScrollArea::begin(Rectangle area, float contentHeight) {
    area_ = area;
    contentHeight_ = contentHeight;
    scrolls_ = contentHeight > area.height + 1;  // 1: sizes are rounded to whole pixels
    if (!scrolls_) {
        up_ = 0;
        dragging_ = false;
        return 0;
    }
    const float most = contentHeight - area.height;
    up_ = std::clamp(up_, 0.0f, most);

    const Vector2 mouse = mousePosition();
    const bool inside = CheckCollisionPointRec(mouse, area);
    const Rectangle bar = knob();
    const Rectangle grip{bar.x - 3, bar.y, bar.width + 6, bar.height};  // easier to hit
    const bool overBar = CheckCollisionPointRec(mouse, grip);
    if (overBar && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        dragging_ = true;
        grabbedAt_ = mouse.y - bar.y;
    }
    dragging_ = dragging_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (dragging_) {
        up_ = (mouse.y - grabbedAt_ - area.y) / (area.height - bar.height) * most;
    } else if (inside) {
        up_ -= GetMouseWheelMove() * kNotch;
    }
    up_ = std::clamp(up_, 0.0f, most);

    // What is cut off must not light up or take clicks. But with the button held down since before,
    // a slider in here may be following the mouse, also outside the area.
    const bool held = IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    hidMouse_ = !mouseHidden() && (dragging_ || overBar || (!inside && !held));
    if (hidMouse_) {
        hideMouse(true);
    }
    beginClip(area);
    return up_;
}

void ScrollArea::end(const Theme& theme) {
    if (!scrolls_) {
        return;
    }
    if (hidMouse_) {
        hideMouse(false);
    }
    const Rectangle bar = knob();
    DrawRectangleRounded(bar, 1, 6, dragging_ ? theme.text : Fade(theme.textMuted, 0.6f));
    endClip();
}

}  // namespace ff
