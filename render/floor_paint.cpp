#include "render/floor_paint.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace ff {

namespace {

constexpr float kWordsSize = 1.24f;     // always the same, like a stencil
constexpr float kReadableWords = 0.5f;  // smaller than this, a painted box is better

Cell cellAt(const Map& map, int x, int y) {
    return map.contains(x, y) ? map.at(x, y) : Cell::Wall;
}

// The drop-off cells in groups that hang together.
std::vector<std::vector<GridPos>> groupsOf(const Map& map) {
    std::vector<std::vector<GridPos>> groups;
    std::vector<bool> seen(static_cast<std::size_t>(map.width() * map.height()), false);
    const auto visit = [&](std::vector<GridPos>& group, int x, int y) {
        if (cellAt(map, x, y) != Cell::DropOff) {
            return;
        }
        const auto index = static_cast<std::size_t>(y * map.width() + x);
        if (!seen[index]) {
            seen[index] = true;
            group.push_back({x, y});
        }
    };
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            std::vector<GridPos> group;
            visit(group, x, y);
            for (std::size_t i = 0; i < group.size(); ++i) {  // grows while we walk through it
                const GridPos p = group[i];
                visit(group, p.x - 1, p.y);
                visit(group, p.x + 1, p.y);
                visit(group, p.x, p.y - 1);
                visit(group, p.x, p.y + 1);
            }
            if (!group.empty()) {
                groups.push_back(std::move(group));
            }
        }
    }
    return groups;
}

struct CellBox {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int size() const { return width * height; }
};

// The biggest rectangle of drop-off cells among `cells`, which is one group.
CellBox biggestBox(const Map& map, const std::vector<GridPos>& cells) {
    CellBox best;
    for (const GridPos& corner : cells) {  // the top left corner; try every height below it
        int width = map.width();
        for (int height = 1; cellAt(map, corner.x, corner.y + height - 1) == Cell::DropOff; ++height) {
            int row = 0;
            while (row < width && cellAt(map, corner.x + row, corner.y + height - 1) == Cell::DropOff) {
                ++row;
            }
            width = row;
            const CellBox box{corner.x, corner.y, width, height};
            if (box.size() > best.size()) {
                best = box;
            }
        }
    }
    return best;
}

// The words lie along the biggest rectangle in the area, and are repeated in a bigger one. Only a
// rectangle that is too narrow makes them smaller.
std::vector<PaintedWords> wordsIn(const CellBox& box, float lengthOfWords, float smallest) {
    const bool down = box.height > box.width;
    const float length = static_cast<float>(down ? box.height : box.width);
    const float room = static_cast<float>(down ? box.width : box.height);
    const float size = std::min({kWordsSize, room * 0.62f, length * 0.8f / lengthOfWords});
    std::vector<PaintedWords> words;
    if (size < kReadableWords || size < smallest) {
        return words;
    }
    const int times = std::max(1, static_cast<int>(length / (size * lengthOfWords * 1.6f)));
    const int rows = std::max(1, static_cast<int>(room / (size * 3.2f)));
    for (int i = 0; i < times * rows; ++i) {
        const float along = length * (static_cast<float>(i % times) + 0.5f) / static_cast<float>(times);
        const float across = room * (static_cast<float>(i / times) + 0.5f) / static_cast<float>(rows);
        words.push_back({static_cast<float>(box.x) + (down ? across : along),
                         static_cast<float>(box.y) + (down ? along : across), size, down});
    }
    return words;
}

}  // namespace

std::vector<DropOffArea> dropOffAreas(const Map& map, float lengthOfWords, float smallest) {
    std::vector<DropOffArea> areas;
    for (std::vector<GridPos>& cells : groupsOf(map)) {
        std::vector<PaintedWords> words = wordsIn(biggestBox(map, cells), lengthOfWords, smallest);
        areas.push_back({std::move(cells), std::move(words)});
    }
    return areas;
}

std::vector<PaintBox> zoneBorder(const Map& map, GridPos cell, float thick) {
    const Cell zone = cellAt(map, cell.x, cell.y);
    const auto ends = [&](int dx, int dy) { return cellAt(map, cell.x + dx, cell.y + dy) != zone; };
    const float x = static_cast<float>(cell.x);
    const float y = static_cast<float>(cell.y);
    std::vector<PaintBox> border;
    if (ends(0, -1)) border.push_back({x, y, 1, thick});
    if (ends(0, 1)) border.push_back({x, y + 1 - thick, 1, thick});
    if (ends(-1, 0)) border.push_back({x, y, thick, 1});
    if (ends(1, 0)) border.push_back({x + 1 - thick, y, thick, 1});
    return border;
}

// Every floor cell gets the piece that lies in it, so a block can have any shape.
std::vector<PaintBox> shelfLines(const Map& map, float away, float thick) {
    std::vector<PaintBox> lines;
    const float far = 1 - away - thick;  // two blocks can share an aisle, each with its own line
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) != Cell::Floor) {
                continue;
            }
            const auto shelf = [&](int dx, int dy) {
                return cellAt(map, x + dx, y + dy) == Cell::Shelf;
            };
            const auto line = [&](float x0, float y0, float x1, float y1) {
                lines.push_back({static_cast<float>(x) + x0, static_cast<float>(y) + y0, x1 - x0, y1 - y0});
            };
            // Next to a shelf: a line along it, up to the next line if there is a shelf there too.
            const float left = shelf(-1, 0) ? away : 0;
            const float right = shelf(1, 0) ? 1 - away : 1;
            const float top = shelf(0, -1) ? away : 0;
            const float bottom = shelf(0, 1) ? 1 - away : 1;
            if (shelf(-1, 0)) line(away, top, away + thick, bottom);
            if (shelf(1, 0)) line(far, top, far + thick, bottom);
            if (shelf(0, -1)) line(left, away, right, away + thick);
            if (shelf(0, 1)) line(left, far, right, far + thick);
            // A shelf that only touches a corner of this cell: the line goes round it here.
            for (const int dy : {-1, 1}) {
                for (const int dx : {-1, 1}) {
                    if (shelf(dx, dy) && !shelf(dx, 0) && !shelf(0, dy)) {
                        const float cx = dx < 0 ? away : far;
                        const float cy = dy < 0 ? away : far;
                        line(dx < 0 ? 0 : cx, cy, dx < 0 ? cx + thick : 1, cy + thick);
                        line(cx, dy < 0 ? 0 : cy, cx + thick, dy < 0 ? cy + thick : 1);
                    }
                }
            }
        }
    }
    return lines;
}

}  // namespace ff
