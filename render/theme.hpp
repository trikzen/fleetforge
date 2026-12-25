#pragma once

#include <array>

#include "engine/config.hpp"
#include "raylib.h"

namespace ff {

// Every colour a theme can change: the map, and the top bar and cards around it.
// The status colours (robots, shelves with orders) are not here on purpose: they mean the
// same in every theme, see render/status_colours.hpp.
struct Theme {
    const char* name;  // shown on the theme button

    // Map side
    Color background;  // behind the map and its legend; also the thin grid lines
    Color floor;
    Color wall;
    Color shelf;
    Color dropOff;
    Color charger;     // charging station, behind its bolt
    Color route;       // dots along a robot's planned route
    Color robotRing;   // thin ring round each robot; fully transparent = no ring

    // Top bar and cards
    Color topBar;
    Color panel;       // behind the cards
    Color card;
    Color line;        // card borders, the edges of the top bar and the panel
    Color text;
    Color logoText;    // the letters of the FleetForge name
    Color textMuted;   // card titles, labels of sub-settings, hints, the legend
    Color control;     // buttons, unchosen choices, counters in the top bar
    Color controlHover;
    Color track;       // empty part of a slider, a switch that is off
    Color accent;      // chosen button, switch on, filled part of a slider
    Color accentText;  // text on the accent colour

    // Charts on the Analytics tab
    std::array<Color, 3> chartLines;  // one per compared run; a chart with one line uses the first
    Color chartGrid;
    Color chartRest;   // the part of a filled area that isn't the point, e.g. robots not busy
    std::array<Color, 6> shelfScale;  // shelf popularity, from few orders to many
};

const Theme& themeFor(ThemeKind kind);

// The colours of the map side in the realistic look, whatever the theme of the app is.
const Theme& mapThemeFor(Shift shift);

}  // namespace ff
