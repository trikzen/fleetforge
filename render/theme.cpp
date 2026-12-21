#include "render/theme.hpp"

namespace ff {

namespace {

// Designated initializers (.name = ...), the same as in C99. C++ got them in C++20, and here
// they must be in the order the struct declares them.
constexpr Theme kLight = {
    .name = "Light",
    .background = {0, 0, 0, 255},
    .floor = {245, 245, 245, 255},
    .wall = {80, 80, 80, 255},
    .shelf = {200, 200, 200, 255},
    .dropOff = {0, 228, 48, 255},
    .charger = {196, 160, 245, 255},
    .route = {102, 191, 255, 255},
    .robotRing = {0, 0, 0, 0},
    .text = {245, 245, 245, 255},
    .accentText = {102, 191, 255, 255},
    .panel = {226, 229, 235, 255},
    .panelText = {28, 31, 38, 255},
    .panelHint = {92, 98, 112, 255},
    .control = {252, 253, 255, 255},
    .controlHover = {205, 226, 252, 255},
    .track = {190, 195, 205, 255},
    .border = {28, 31, 38, 255},
    .selected = {0, 121, 241, 255},
    .selectedText = {255, 255, 255, 255},
};

constexpr Theme kDark = {
    .name = "Dark",
    .background = {22, 23, 27, 255},
    .floor = {44, 47, 54, 255},
    .wall = {84, 89, 101, 255},
    .shelf = {112, 118, 132, 255},
    .dropOff = {24, 92, 88, 255},
    .charger = {96, 66, 150, 255},
    .route = {92, 150, 225, 255},
    .robotRing = {170, 208, 255, 255},
    .text = {245, 245, 245, 255},
    .accentText = {102, 191, 255, 255},
    .panel = {38, 40, 46, 255},
    .panelText = {240, 242, 245, 255},
    .panelHint = {158, 165, 180, 255},
    .control = {72, 76, 86, 255},
    .controlHover = {92, 98, 112, 255},
    .track = {25, 26, 30, 255},
    .border = {12, 13, 16, 255},
    .selected = {0, 121, 241, 255},
    .selectedText = {255, 255, 255, 255},
};

}  // namespace

const Theme& themeFor(ThemeKind kind) {
    switch (kind) {
        case ThemeKind::Light: return kLight;
        case ThemeKind::Dark:  return kDark;
    }
    return kLight;  // can't happen; keeps the compiler happy
}

}  // namespace ff
