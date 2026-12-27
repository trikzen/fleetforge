#pragma once

#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff {

// What is painted on the warehouse floor, for the 2D and the 3D view alike. Everything is in cells:
// (0, 0) is the top left corner of the map and (0.5, 0.5) the middle of its first cell. Only numbers
// in and numbers out, so it can be tested without a window.

constexpr const char* kDropOffWords = "DROP OFF";

struct PaintBox {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;
};

struct PaintedWords {
    float x = 0;  // their middle
    float y = 0;
    float size = 0;     // how high the letters are
    bool down = false;  // turned a quarter: they read from the top to the bottom
};

// Drop-off cells that hang together: one painted area, with words on it.
struct DropOffArea {
    std::vector<GridPos> cells;
    std::vector<PaintedWords> words;  // none if it is too small to read them
};

// lengthOfWords: how long the words are when they are 1 high, which depends on the font.
// smallest: words that would be smaller than this are left out.
std::vector<DropOffArea> dropOffAreas(const Map& map, float lengthOfWords, float smallest);

// The line of one cell's border on each side where the zone ends, `thick` wide and inside the cell.
std::vector<PaintBox> zoneBorder(const Map& map, GridPos cell, float thick);

// A line round each block of shelves, `away` from them. The pieces don't run through things or
// across an aisle.
std::vector<PaintBox> shelfLines(const Map& map, float away, float thick);

}  // namespace ff
