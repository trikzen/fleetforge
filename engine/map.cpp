#include "engine/map.hpp"

#include <stdexcept>

namespace ff {

Map::Map(int width, int height) : width_(width), height_(height) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("map width and height must be positive");
    }
    cells_.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), Cell::Floor);
}

bool Map::contains(int x, int y) const {
    return x >= 0 && x < width_ && y >= 0 && y < height_;
}

Cell Map::at(int x, int y) const { return cells_[index(x, y)]; }

void Map::set(int x, int y, Cell cell) { cells_[index(x, y)] = cell; }

bool Map::isWalkable(GridPos pos) const {
    if (!contains(pos.x, pos.y)) {
        return false;
    }
    const Cell cell = at(pos.x, pos.y);
    return cell == Cell::Floor || cell == Cell::DropOff;
}

// Turns a 2D position into a position in the flat array.
std::size_t Map::index(int x, int y) const {
    if (!contains(x, y)) {
        throw std::out_of_range("cell is outside the map");
    }
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
           static_cast<std::size_t>(x);
}

}  // namespace ff
