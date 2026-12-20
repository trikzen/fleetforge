#pragma once

#include <string>
#include <vector>

#include "engine/map.hpp"

namespace ff::test {

// Builds a Map from rows of text, so a test can show its map right next to it.
// Uses the same characters as the map files: # wall, S shelf, . floor, P packing.
inline Map makeMap(const std::vector<std::string>& rows) {
    Map map(static_cast<int>(rows[0].size()), static_cast<int>(rows.size()));
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            switch (rows[y][x]) {
                case '#': map.set(x, y, Cell::Wall); break;
                case 'S': map.set(x, y, Cell::Shelf); break;
                case 'P': map.set(x, y, Cell::DropOff); break;
                default: break;  // floor
            }
        }
    }
    return map;
}

}  // namespace ff::test
