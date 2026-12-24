#pragma once

#include <string>
#include <vector>

#include "editor/core/map_checks.hpp"
#include "engine/map.hpp"
#include "raylib.h"
#include "render/renderer.hpp"
#include "render/text.hpp"
#include "render/theme.hpp"

// What the editor and its Open screen both draw: a map without a simulation, and its checks.
namespace ff::editor {

// The biggest square cells that fit, in the middle of the area.
MapLayout fitMap(const Map& map, Rectangle area);

// Flat cells in the theme's colours. Cells marked in cutOff (one per cell, or empty for none) get
// amber stripes.
void drawMap(const Map& map, const MapLayout& layout, const Theme& theme,
             const std::vector<bool>& cutOff = {});

// The list of checks: a tick, an exclamation mark or a cross before each. Returns its height.
float drawChecks(const std::vector<Check>& checks, Rectangle area, const Theme& theme);

// Text over as many lines as it needs. Returns the height.
float drawWrapped(const std::string& text, Rectangle area, TextStyle style, Color colour);

}  // namespace ff::editor
