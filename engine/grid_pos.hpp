#pragma once

namespace ff {

// A cell position on the map: x is the column, y is the row.
struct GridPos {
    int x = 0;
    int y = 0;

    // "= default" asks the compiler to write ==, comparing x and y.
    bool operator==(const GridPos&) const = default;
};

}  // namespace ff
