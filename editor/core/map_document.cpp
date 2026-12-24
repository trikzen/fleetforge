#include "editor/core/map_document.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace ff::editor {

MapDocument::MapDocument(std::string name, Map map) : name_(std::move(name)), map_(std::move(map)) {}

GridPos MapDocument::inside(GridPos at) const {
    return {std::clamp(at.x, 0, map_.width() - 1), std::clamp(at.y, 0, map_.height() - 1)};
}

void MapDocument::beginStroke(Tool tool, Cell paint, GridPos at) {
    endStroke();  // in case the last one never got its end
    at = inside(at);
    stroke_ = Stroke{tool, paint, at, at, map_};
    dragTo(at);
}

void MapDocument::dragTo(GridPos at) {
    if (!stroke_) {
        return;
    }
    at = inside(at);
    Stroke& s = *stroke_;
    switch (s.tool) {
        case Tool::Brush:
            // The mouse can jump several cells between two frames, so join the dots.
            drawLine(s.last, at, s.paint);
            break;
        case Tool::Line:
            map_ = s.before;  // the line follows the mouse: take the last one away first
            drawLine(s.from, at, s.paint);
            break;
        case Tool::Box:
            map_ = s.before;
            for (int y = std::min(s.from.y, at.y); y <= std::max(s.from.y, at.y); ++y) {
                for (int x = std::min(s.from.x, at.x); x <= std::max(s.from.x, at.x); ++x) {
                    put({x, y}, s.paint);
                }
            }
            break;
        case Tool::Fill:
            fill(s.from, s.paint);  // where it was pressed; dragging changes nothing
            break;
    }
    s.last = at;
}

void MapDocument::endStroke() {
    if (!stroke_) {
        return;
    }
    if (!(stroke_->before == map_)) {  // painting floor on floor is not a step
        remember({std::move(stroke_->before), std::nullopt});
    }
    stroke_.reset();
}

// Every cell on the straight line between two cells, also when it is steep.
void MapDocument::drawLine(GridPos from, GridPos to, Cell cell) {
    const int steps = std::max({std::abs(to.x - from.x), std::abs(to.y - from.y), 1});
    for (int i = 0; i <= steps; ++i) {
        const double share = static_cast<double>(i) / steps;
        put({static_cast<int>(std::lround(from.x + (to.x - from.x) * share)),
             static_cast<int>(std::lround(from.y + (to.y - from.y) * share))},
            cell);
    }
}

// Like the paint bucket in a drawing program: this cell and everything of the same kind that is
// joined to it by its sides.
void MapDocument::fill(GridPos from, Cell cell) {
    const Cell old = map_.at(from.x, from.y);
    if (old == cell) {
        return;
    }
    std::vector<GridPos> todo = {from};
    put(from, cell);
    while (!todo.empty()) {
        const GridPos here = todo.back();
        todo.pop_back();
        for (const GridPos d : {GridPos{1, 0}, GridPos{-1, 0}, GridPos{0, 1}, GridPos{0, -1}}) {
            const GridPos next{here.x + d.x, here.y + d.y};
            if (map_.contains(next.x, next.y) && map_.at(next.x, next.y) == old) {
                put(next, cell);
                todo.push_back(next);
            }
        }
    }
}

void MapDocument::resize(int width, int height) {
    width = std::clamp(width, kMinMapSize, kMaxMapWidth);
    height = std::clamp(height, kMinMapSize, kMaxMapHeight);
    if (width == map_.width() && height == map_.height()) {
        return;  // before endStroke: the page asks for the size it has in every frame
    }
    endStroke();
    // Which old column (or row) a new one shows: the last stays the last, because that is the
    // outer wall. -1 for one that is new.
    const auto oldIndex = [](int i, int newSize, int oldSize) {
        return i == newSize - 1 ? oldSize - 1 : i < oldSize - 1 ? i : -1;
    };
    Map next(width, height);  // all floor
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int oldX = oldIndex(x, width, map_.width());
            const int oldY = oldIndex(y, height, map_.height());
            const bool onEdge = x == 0 || y == 0 || x == width - 1 || y == height - 1;
            if (oldX >= 0 && oldY >= 0) {
                next.set(x, y, map_.at(oldX, oldY));
            } else if (onEdge) {
                next.set(x, y, Cell::Wall);  // the wall that got longer
            }
        }
    }
    remember({std::exchange(map_, std::move(next)), std::nullopt});
}

void MapDocument::replace(std::string name, Map map) {
    endStroke();
    // std::exchange: puts the new value in and hands back the old one.
    remember({std::exchange(map_, std::move(map)), std::exchange(name_, std::move(name))});
}

void MapDocument::remember(Step before) {
    undo_.push_back(std::move(before));
    if (undo_.size() > kUndoSteps) {
        undo_.erase(undo_.begin());
    }
    redo_.clear();  // you went another way
}

void MapDocument::undo() { swapWith(undo_, redo_); }
void MapDocument::redo() { swapWith(redo_, undo_); }

void MapDocument::swapWith(std::vector<Step>& from, std::vector<Step>& to) {
    if (stroking() || from.empty()) {
        return;
    }
    Step step = std::move(from.back());
    from.pop_back();
    std::swap(map_, step.map);
    if (step.name) {
        std::swap(name_, *step.name);
    }
    to.push_back(std::move(step));
}

Map blankMap(int width, int height) {
    Map map(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1) {
                map.set(x, y, Cell::Wall);
            }
        }
    }
    return map;
}

}  // namespace ff::editor
