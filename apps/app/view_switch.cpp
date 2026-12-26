#include "apps/app/view_switch.hpp"

#include <string>
#include <vector>

#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kMargin = 14;  // from the edges of the map's area
constexpr float kGap = 10;     // between the two groups
constexpr float kPad = 4;      // round the buttons of a group
constexpr float kButton = 28;  // height
constexpr float kViewWidth = 48;
constexpr float kCameraWidth = 92;
constexpr float kForFps = 96;  // the frame counter is at the top left

constexpr float groupWidth(float button, float count) { return button * count + 2 * kPad; }

Rectangle viewGroup(Rectangle mapArea) {
    const float width = groupWidth(kViewWidth, 2);
    return {mapArea.x + mapArea.width - kMargin - width, mapArea.y + kMargin, width,
            kButton + 2 * kPad};
}

// To the left of the first group, or under it where the map is too narrow for that.
Rectangle cameraGroup(Rectangle mapArea) {
    const Rectangle view = viewGroup(mapArea);
    const float width = groupWidth(kCameraWidth, 3);
    if (view.x - kGap - width >= mapArea.x + kMargin + kForFps) {
        return {view.x - kGap - width, view.y, width, view.height};
    }
    return {view.x + view.width - width, view.y + view.height + kGap, width, view.height};
}

}  // namespace

bool ViewSwitch::draw(Rectangle mapArea, const Theme& theme, Settings& settings, bool blocked) {
    widgets_.begin(theme, blocked);
    const auto group = [&](Rectangle box, const std::vector<std::string>& names, int current) {
        DrawRectangleRounded(box, 0.2f, 6, theme.card);
        DrawRectangleRoundedLinesEx(box, 0.2f, 6, 1, theme.line);
        return widgets_.choice({box.x + kPad, box.y + kPad, box.width - 2 * kPad, kButton}, names,
                               current);
    };

    const bool in3D = settings.in3D();
    const Rectangle view = viewGroup(mapArea);
    const bool wants3D = group(view, {"2D", "3D"}, in3D ? 1 : 0) == 1;
    if (wants3D != in3D) {
        settings.show3D(wants3D);
    }
    if (failed_ && !in3D) {
        const std::string text = "3D couldn't start on this computer";
        const Vector2 size = measureText(text, TextStyle::Small);
        const Rectangle box{view.x + view.width - size.x - 16, view.y + view.height + kGap,
                            size.x + 16, size.y + 12};
        DrawRectangleRounded(box, 0.2f, 6, theme.card);
        drawText(text, {box.x + 8, box.y + 6}, TextStyle::Small, theme.text);
    }
    if (!in3D) {
        return false;
    }

    const Rectangle cameras = cameraGroup(mapArea);
    const int now = static_cast<int>(settings.camera);
    const int chosen = group(cameras, {"Free", "Follow", "Robot eye"}, now);
    settings.camera = static_cast<view3d::CameraMode>(chosen);
    const Rectangle freeButton{cameras.x, cameras.y, cameras.width / 3, cameras.height};
    return now == 0 && widgets_.clicked(freeButton);
}

bool ViewSwitch::covers(Vector2 point, Rectangle mapArea, const Settings& settings) {
    return CheckCollisionPointRec(point, viewGroup(mapArea)) ||
           (settings.in3D() && CheckCollisionPointRec(point, cameraGroup(mapArea)));
}

}  // namespace ff
