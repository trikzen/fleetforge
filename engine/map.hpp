#pragma once

#include <cstddef>
#include <vector>

namespace ff {

// NoAccess: a place where robots may never go, such as machinery or stacked boxes. It works like
// a wall, but is drawn as a marked zone.
enum class Cell { Floor, Wall, Shelf, DropOff, Charger, NoAccess };

// A grid of cells. x is the column, y is the row, and (0, 0) is the top left.
// It doesn't know which file format it came from; that is the loaders' job.
class Map {
public:
    Map(int width, int height);  // every cell starts as Floor

    int width() const { return width_; }
    int height() const { return height_; }
    bool contains(int x, int y) const;

    // Both throw std::out_of_range if (x, y) is outside the map.
    Cell at(int x, int y) const;
    void set(int x, int y, Cell cell);

    // Same size and the same cells.
    bool operator==(const Map&) const = default;

private:
    std::size_t index(int x, int y) const;

    int width_;
    int height_;
    std::vector<Cell> cells_;  // one flat array, stored row after row
};

}  // namespace ff
