#pragma once

#include <optional>
#include <string>
#include <vector>

#include "apps/app/widgets.hpp"
#include "editor/core/map_files.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff::editor {

// The Open screen: a tile for an empty map and for every map file, and a bigger picture of the
// chosen one with its checks. It lies over the editor and changes nothing until you press Open.
class OpenDialog {
public:
    struct Entry {
        OpenedMap map;
        std::string path;  // empty for the empty map
    };

    // Reads the folders again, so a map you just saved is there too.
    void show(const std::vector<std::string>& folders);
    // Adds a file from somewhere else and chooses it. Call show() first.
    void addFile(const std::string& path);
    bool isOpen() const { return open_; }

    // Returns the map to open, if the button was pressed this frame.
    std::optional<Entry> draw(Rectangle page, const Theme& theme, int robots,
                              bool underCard);

private:
    void drawTiles(Rectangle area);
    void drawBrowse(Rectangle area);

    Widgets widgets_;
    std::vector<Entry> entries_;
    std::size_t chosen_ = 0;
    int firstRow_ = 0;  // of the tiles, for scrolling
    int rows_ = 3;      // of tiles, on screen at once
    bool open_ = false;
};

}  // namespace ff::editor
