#include "apps/app/map_buttons.hpp"

#include <algorithm>

namespace ff {

namespace {

constexpr float kMenuButtonWidth = 84;
constexpr float kViewWidth = 104;  // two buttons of 48

}  // namespace

bool contains(const Box& box, float x, float y) {
    return x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
}

MapButtons placeMapButtons(const Box& map) {
    const float rightEnd = map.x + map.width - kMapMargin;
    const float firstRow = map.y + kMapMargin;
    float right = rightEnd;  // where the next group ends
    float y = firstRow;
    const auto place = [&](float width) {
        width = std::min(width, map.width - 2 * kMapMargin);
        const float leftEnd = map.x + kMapMargin + (y == firstRow ? kForFps : 0);
        if (right - width < leftEnd) {
            right = rightEnd;
            y += kGroupHeight + kMapGap;
        }
        const Box box{right - width, y, width, kGroupHeight};
        right = box.x - kMapGap;
        return box;
    };
    // In this order: a list in braces is worked out from left to right.
    return {place(kMenuButtonWidth), place(kViewWidth), place(kCamerasWidth)};
}

float buttonsBottom(const MapButtons& buttons, bool in3D) {
    const Box& last = in3D ? buttons.cameras : buttons.view;
    return last.y + last.height;
}

float menuWidth(const Box& map) { return std::min(kMenuWidth, map.width - 2 * kMapMargin); }

Box placeMenu(const Box& map, bool in3D, float contentHeight) {
    const float width = menuWidth(map);
    const float top = buttonsBottom(placeMapButtons(map), in3D) + kMapGap;
    const float room = std::max(0.0f, map.y + map.height - kMapMargin - top);
    return {map.x + map.width - kMapMargin - width, top, width, std::min(contentHeight, room)};
}

bool overMapButtons(const Box& map, bool in3D, bool menuOpen, float contentHeight, float x,
                    float y) {
    const MapButtons buttons = placeMapButtons(map);
    return contains(buttons.menuButton, x, y) || contains(buttons.view, x, y) ||
           (in3D && contains(buttons.cameras, x, y)) ||
           (menuOpen && contains(placeMenu(map, in3D, contentHeight), x, y));
}

}  // namespace ff
