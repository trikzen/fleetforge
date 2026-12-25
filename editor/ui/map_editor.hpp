#pragma once

#include <optional>
#include <string>

#include "apps/app/scroll_area.hpp"
#include "apps/app/widgets.hpp"
#include "editor/core/map_checks.hpp"
#include "editor/core/map_document.hpp"
#include "editor/ui/open_dialog.hpp"
#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff::editor {

// What the app gets when you press Run this map. It always has what the simulation needs: a shelf,
// a packing station and room for the robots.
struct MapToRun {
    std::string name;
    Map map;
};

// The Map editor page. This is all the app sees of the editor; the editor knows nothing about the
// app, the running simulation or the other pages.
class MapEditor {
public:
    // Starts on this map. Maps are saved in mapFolder/saved, next to the ones that came with the app.
    MapEditor(std::string name, Map map, std::string mapFolder);

    // One frame: takes the mouse and the keys, and draws. `bar` is the free part of the top bar,
    // `page` everything under it. `robots` is how many the simulation will start with.
    // `underCard`: a card of the app lies over the page, and Escape and Enter are for that one.
    std::optional<MapToRun> draw(Rectangle bar, Rectangle page, const Theme& theme, int robots,
                                 bool underCard);

    // True while a name is typed; the app's keys are not shortcuts then.
    bool isTyping() const { return widgets_.typing(); }

private:
    void handleKeys();
    void paint(const MapLayout& layout, std::optional<GridPos> hovered);
    void drawCanvas(Rectangle area, const MapLayout& layout, std::optional<GridPos> hovered,
                    const MapChecks& checks) const;
    void drawPanel(Rectangle area, const MapChecks& checks);
    void drawNameAndSize(Rectangle area);
    bool drawBar(Rectangle area, bool canRun);  // true when Run was pressed
    void save();
    void openFrom(const OpenDialog::Entry& entry);
    void say(const std::string& text);

    std::string savedFolder() const { return mapFolder_ + "/saved"; }

    MapDocument document_;
    std::string mapFolder_;
    Widgets widgets_;
    float checksHeight_ = 0;  // of the list of checks, the last time it was drawn
    ScrollArea scroll_;  // the cards on the right, in a low window
    OpenDialog dialog_;
    Cell paint_ = Cell::Shelf;
    Tool tool_ = Tool::Brush;
    int strokeButton_ = MOUSE_BUTTON_LEFT;  // the one held down during a stroke
    std::string nameText_;                  // what is in the name box while you type
    std::string file_;                      // where this map was saved or opened, or empty
    std::string replacing_;                 // press Save again to replace this file
    std::string said_;                      // the message in the top bar
    double sayUntil_ = 0;
};

}  // namespace ff::editor
