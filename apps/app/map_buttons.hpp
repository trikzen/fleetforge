#pragma once

namespace ff {

// Where the buttons on the map go, and the View menu under them. Only numbers in and numbers out,
// so it can be tested without a window.

// raylib's Rectangle, but this file does without raylib.
struct Box {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;
};
bool contains(const Box& box, float x, float y);

constexpr float kMapMargin = 14;     // from the edges of the map's area
constexpr float kMapGap = 10;        // between the groups, and above the menu
constexpr float kGroupPad = 4;       // round the buttons of a group
constexpr float kGroupHeight = 36;   // of a group: a button of 28 and the space round it
constexpr float kForFps = 96;        // kept free at the top left, for the frame counter in 3D
constexpr float kCamerasWidth = 284;  // three buttons of 92; less where the map is narrower than that
constexpr float kMenuWidth = 340;

struct MapButtons {
    Box menuButton;  // View or Hide
    Box view;        // 2D or 3D
    Box cameras;     // only there in 3D
};

// In a row from the right end of the map to the left. What doesn't fit next to the frame counter any
// more goes to a next row. 2D or 3D makes no difference, so no button moves when you switch.
MapButtons placeMapButtons(const Box& map);

// Where the lowest row of buttons ends.
float buttonsBottom(const MapButtons& buttons, bool in3D);

// The open menu: under all the buttons, and always inside the map. If there is less room than
// `contentHeight`, it is only as high as fits.
float menuWidth(const Box& map);
Box placeMenu(const Box& map, bool in3D, float contentHeight);

// Whether a point is on a button, or on the menu while that is open. The map under them must not see
// the mouse then.
bool overMapButtons(const Box& map, bool in3D, bool menuOpen, float contentHeight, float x, float y);

}  // namespace ff
