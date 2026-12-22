#pragma once

#include "engine/config.hpp"
#include "raylib.h"

namespace ff {

// Every colour a theme can change, for the map and for the control panel next to it.
// The status colours (robots, shelves with orders) are not here on purpose: they mean the
// same in every theme, see render/status_colours.hpp.
struct Theme {
    const char* name;  // shown on the theme button

    // Map
    Color background;
    Color floor;
    Color wall;
    Color shelf;
    Color dropOff;
    Color charger;     // charging station
    Color route;       // dots along a robot's planned route
    Color robotRing;   // thin ring round each robot; fully transparent = no ring
    Color text;        // counters above the map
    Color accentText;  // strategy name above the map

    // Control panel
    Color panel;
    Color panelText;
    Color panelHint;   // small print
    Color control;     // buttons
    Color controlHover;
    Color track;       // empty part of a slider
    Color border;      // also the lines between groups and the hard shadows
    Color selected;    // chosen button, filled part of a slider
    Color selectedText;
};

const Theme& themeFor(ThemeKind kind);

}  // namespace ff
