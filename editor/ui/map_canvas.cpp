#include "editor/ui/map_canvas.hpp"

#include <algorithm>
#include <sstream>

namespace ff::editor {

namespace {

// Chosen to be readable on both the light and the dark cards. The shapes differ too, for people
// who can't tell the colours apart.
constexpr Color kOk = {36, 150, 92, 255};
constexpr Color kWarning = {214, 129, 0, 255};
constexpr Color kError = {229, 57, 53, 255};
constexpr Color kStripe = {240, 150, 10, 255};

Color colourOf(Cell cell, const Theme& theme) {
    switch (cell) {
        case Cell::Floor:   return theme.floor;
        case Cell::Wall:    return theme.wall;
        case Cell::Shelf:   return theme.shelf;
        case Cell::DropOff: return theme.dropOff;
        case Cell::Charger: return theme.charger;
        case Cell::NoAccess: return kNoAccessBase;  // under its stripes
    }
    return MAGENTA;  // can't happen; bright, so a forgotten cell type stands out
}

void drawMark(Check::Level level, Vector2 c) {
    constexpr float kThick = 2.2f;
    switch (level) {
        case Check::Level::Ok:
            DrawLineEx({c.x - 5, c.y}, {c.x - 1.5f, c.y + 4}, kThick, kOk);
            DrawLineEx({c.x - 1.5f, c.y + 4}, {c.x + 5, c.y - 4}, kThick, kOk);
            break;
        case Check::Level::Warning:
            DrawRectangleRec({c.x - 1.2f, c.y - 6, 2.4f, 7.5f}, kWarning);
            DrawRectangleRec({c.x - 1.2f, c.y + 3.5f, 2.4f, 2.4f}, kWarning);
            break;
        case Check::Level::Error:
            DrawLineEx({c.x - 4, c.y - 4}, {c.x + 4, c.y + 4}, kThick, kError);
            DrawLineEx({c.x - 4, c.y + 4}, {c.x + 4, c.y - 4}, kThick, kError);
            break;
    }
}

}  // namespace

MapLayout fitMap(const Map& map, Rectangle area) {
    const int width = static_cast<int>(area.width);
    const int height = static_cast<int>(area.height);
    MapLayout at;
    at.cellSize = std::max(1, std::min(width / map.width(), height / map.height()));
    at.left = static_cast<int>(area.x) + (width - at.cellSize * map.width()) / 2;
    at.top = static_cast<int>(area.y) + (height - at.cellSize * map.height()) / 2;
    return at;
}

void drawMap(const Map& map, const MapLayout& at, const Theme& theme,
             const std::vector<bool>& cutOff) {
    const float size = static_cast<float>(at.cellSize);
    const float gap = at.cellSize > 4 ? 1.0f : 0.0f;  // thin grid line between cells
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const float left = static_cast<float>(at.left + x * at.cellSize);
            const float top = static_cast<float>(at.top + y * at.cellSize);
            const Rectangle box{left, top, size - gap, size - gap};
            DrawRectangleRec(box, colourOf(map.at(x, y), theme));
            if (map.at(x, y) == Cell::NoAccess) {
                drawNoAccess(map, {x, y}, at);
            }
            if (map.at(x, y) == Cell::Charger && at.cellSize > 6) {
                drawBolt(at.centre(static_cast<float>(x), static_cast<float>(y)), size);
            }
            if (!cutOff.empty() && cutOff[static_cast<std::size_t>(y * map.width() + x)]) {
                DrawRectangleRec(box, Fade(kStripe, 0.22f));
                // Three slanted lines that meet those of the cells next to it.
                const float thick = std::max(1.0f, size * 0.07f);
                const float half = size / 2;
                DrawLineEx({left, top + half}, {left + half, top}, thick, kStripe);
                DrawLineEx({left, top + size}, {left + size, top}, thick, kStripe);
                DrawLineEx({left + half, top + size}, {left + size, top + half}, thick, kStripe);
            }
        }
    }
}

float drawWrapped(const std::string& text, Rectangle area, TextStyle style, Color colour) {
    constexpr float kLine = 20;
    float y = area.y;
    std::string line;
    std::istringstream words(text);
    for (std::string word; words >> word;) {
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && measureText(longer, style).x > area.width) {
            drawText(line, {area.x, y}, style, colour);
            y += kLine;
            line = word;
        } else {
            line = longer;
        }
    }
    drawText(line, {area.x, y}, style, colour);
    return y + kLine - area.y;
}

float drawChecks(const std::vector<Check>& checks, Rectangle area, const Theme& theme) {
    constexpr float kIndent = 24;
    constexpr float kGap = 5;
    float y = area.y;
    for (const Check& check : checks) {
        drawMark(check.level, {area.x + 7, y + 8});
        y += drawWrapped(check.text, {area.x + kIndent, y, area.width - kIndent, 0},
                         TextStyle::Small, theme.text) + kGap;
    }
    return y - area.y;
}

}  // namespace ff::editor
