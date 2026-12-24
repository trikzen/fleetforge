#pragma once

#include <optional>
#include <string>
#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"

namespace ff::editor {

// The sizes a map can have in the editor. The outer wall is part of it.
constexpr int kMinMapSize = 6;
constexpr int kMaxMapWidth = 60;
constexpr int kMaxMapHeight = 40;
constexpr std::size_t kUndoSteps = 100;

enum class Tool { Brush, Line, Box, Fill };

// The map being painted, its name, and everything that can be undone. No window and no mouse:
// the page (editor/ui) turns those into calls to this, and so do the tests.
class MapDocument {
public:
    MapDocument(std::string name, Map map);

    const Map& map() const { return map_; }
    const std::string& name() const { return name_; }
    void rename(std::string name) { name_ = std::move(name); }  // not a step that can be undone

    // One stroke, from pressing the mouse button to letting it go, is one step to undo. The map
    // changes while you drag, so what you see is what you get. Cells outside the map count as the
    // nearest one inside, so a line can be dragged past the edge.
    void beginStroke(Tool tool, Cell paint, GridPos at);
    void dragTo(GridPos at);
    void endStroke();
    bool stroking() const { return stroke_.has_value(); }

    // Makes the map wider, narrower, higher or lower at the right and bottom. The outer wall
    // there moves along; new cells are floor, and making it smaller cuts off what was just inside
    // that wall. Stays within the sizes above.
    void resize(int width, int height);

    // Starts on another map. A step like any other, so opening one by mistake loses nothing.
    void replace(std::string name, Map map);

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo();
    void redo();

private:
    struct Stroke {
        Tool tool;
        Cell paint;
        GridPos from;
        GridPos last;
        Map before;
    };
    // A whole map per step. That sounds like a lot, but the biggest one is 2400 cells.
    struct Step {
        Map map;
        std::optional<std::string> name;  // only if the step also changed the name
    };

    GridPos inside(GridPos at) const;
    void put(GridPos at, Cell cell) { map_.set(at.x, at.y, cell); }
    void drawLine(GridPos from, GridPos to, Cell cell);
    void fill(GridPos from, Cell cell);
    void remember(Step before);
    // Undo and redo are the same thing in two directions.
    void swapWith(std::vector<Step>& from, std::vector<Step>& to);

    std::string name_;
    Map map_;
    std::optional<Stroke> stroke_;
    std::vector<Step> undo_;  // newest last
    std::vector<Step> redo_;
};

// An empty room: floor with a wall round it.
Map blankMap(int width, int height);

}  // namespace ff::editor
