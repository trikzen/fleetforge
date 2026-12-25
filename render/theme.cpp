#include "render/theme.hpp"

namespace ff {

namespace {

// Colours taken from the cards mockups (renderer-2d/revised-panel/cards-light.png and
// cards-dark.png). Designated initializers (.name = ...), the same as in C99. C++ got them in
// C++20, and here they must be in the order the struct declares them.
constexpr Theme kLight = {
    .name = "Light",
    .background = {226, 228, 233, 255},
    .floor = {243, 244, 246, 255},
    .wall = {121, 127, 139, 255},
    .shelf = {143, 150, 162, 255},
    .dropOff = {160, 217, 196, 255},
    .charger = {31, 107, 69, 255},
    .route = {37, 117, 235, 255},
    .robotRing = {0, 0, 0, 0},
    .topBar = {249, 250, 251, 255},
    .panel = {236, 238, 241, 255},
    .card = {250, 251, 252, 255},
    .line = {221, 224, 229, 255},
    .text = {30, 33, 38, 255},
    .logoText = {29, 31, 36, 255},
    .textMuted = {107, 114, 128, 255},
    .control = {229, 231, 235, 255},
    .controlHover = {214, 218, 224, 255},
    .track = {218, 221, 226, 255},
    .accent = {22, 119, 240, 255},
    .accentText = {255, 255, 255, 255},
    .chartLines = {{{37, 125, 224, 255}, {217, 84, 15, 255}, {0, 138, 112, 255}}},
    .chartGrid = {228, 231, 235, 255},
    .chartRest = {200, 205, 213, 255},
    .shelfScale = {{{220, 235, 252, 255}, {182, 213, 248, 255}, {132, 185, 243, 255},
                    {51, 140, 237, 255}, {27, 100, 190, 255}, {14, 61, 126, 255}}},
};

constexpr Theme kDark = {
    .name = "Dark",
    .background = {27, 28, 32, 255},
    .floor = {42, 44, 49, 255},
    .wall = {90, 95, 105, 255},
    .shelf = {143, 148, 157, 255},
    .dropOff = {28, 92, 82, 255},
    .charger = {31, 107, 69, 255},
    .route = {60, 135, 240, 255},
    .robotRing = {170, 208, 255, 255},
    .topBar = {31, 33, 37, 255},
    .panel = {30, 32, 36, 255},
    .card = {37, 39, 44, 255},
    .line = {48, 51, 57, 255},
    .text = {232, 234, 237, 255},
    .logoText = {240, 242, 245, 255},
    .textMuted = {154, 160, 169, 255},
    .control = {52, 55, 61, 255},
    .controlHover = {64, 68, 76, 255},
    .track = {21, 23, 26, 255},
    .accent = {22, 119, 240, 255},
    .accentText = {255, 255, 255, 255},
    .chartLines = {{{51, 140, 237, 255}, {231, 102, 36, 255}, {0, 168, 136, 255}}},
    .chartGrid = {51, 54, 61, 255},
    .chartRest = {91, 96, 107, 255},
    .shelfScale = {{{47, 61, 82, 255}, {27, 75, 128, 255}, {27, 100, 190, 255},
                    {51, 140, 237, 255}, {132, 185, 243, 255}, {204, 227, 253, 255}}},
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
