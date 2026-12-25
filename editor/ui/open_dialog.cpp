#include "editor/ui/open_dialog.hpp"

#include <algorithm>
#include <cmath>

#include "apps/app/cards.hpp"
#include "editor/core/map_document.hpp"
#include "editor/ui/map_canvas.hpp"
#include "editor/ui/pick_file.hpp"
#include "engine/warehouse_scenario.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff::editor {

namespace {

constexpr float kWidth = 1180;
constexpr float kHeight = 780;
constexpr float kPad = 24;
constexpr float kButton = 38;
constexpr float kTile = 152;
constexpr float kTileGap = 12;
constexpr int kColumns = 2;
constexpr int kMostRows = 3;  // of tiles, on screen at once

std::string sizeOf(const Map& map) {
    return std::to_string(map.width()) + " x " + std::to_string(map.height());
}

int rowsOf(std::size_t tiles) { return (static_cast<int>(tiles) + kColumns - 1) / kColumns; }

}  // namespace

void OpenDialog::show(const std::vector<std::string>& folders) {
    entries_.clear();
    entries_.push_back({OpenedMap{"New map", blankMap(30, 20), ""}, ""});
    for (const std::string& folder : folders) {
        for (const std::string& path : mapFilesIn(folder)) {
            entries_.push_back({openMap(path), path});
        }
    }
    chosen_ = 0;
    firstRow_ = 0;
    open_ = true;
}

void OpenDialog::addFile(const std::string& path) {
    entries_.push_back({openMap(path), path});
    chosen_ = entries_.size() - 1;
    firstRow_ = std::max(0, rowsOf(entries_.size()) - rows_);
}

std::optional<OpenDialog::Entry> OpenDialog::draw(Rectangle page, const Theme& theme, int robots,
                                                  bool underCard) {
    widgets_.begin(theme, false);
    DrawRectangleRec(page, Fade(theme.background, 0.8f));
    const float height = std::min(kHeight, page.height - 24);
    const Rectangle box{std::round(page.x + (page.width - kWidth) / 2),
                        std::round(page.y + (page.height - height) / 2), kWidth, height};
    drawCard(box, theme);
    drawText("Open a map", {box.x + kPad, box.y + 18}, TextStyle::Title, theme.text);

    const float top = box.y + 64;
    const float bottom = box.y + box.height - kPad;
    const float left = box.x + kPad;
    constexpr float kLeftWidth = 560;
    // As many rows as fit above the place to drop a file; in a low window that is fewer.
    constexpr float kLeastBrowse = 44;
    rows_ = std::clamp(static_cast<int>((bottom - top - kLeastBrowse) / (kTile + kTileGap)), 1,
                       kMostRows);
    const float tiles = static_cast<float>(rows_) * (kTile + kTileGap) - kTileGap;
    drawTiles({left, top, kLeftWidth, tiles});
    drawBrowse({left, top + tiles + kTileGap, kLeftWidth, bottom - top - tiles - kTileGap});

    // The chosen one, big.
    const float right = left + kLeftWidth + kPad;
    const float width = box.x + box.width - kPad - right;
    const Rectangle picture{right, top, width, std::clamp(bottom - top - 200, 120.0f, 370.0f)};  // 200: the checks and buttons under it
    DrawRectangleRec(picture, theme.background);
    const Entry& entry = entries_[chosen_];
    const bool ok = entry.map.ok();
    float y = picture.y + picture.height + 16;
    drawText(shortenText(entry.map.name, TextStyle::Strong, width - 100), {right, y},
             TextStyle::Strong, theme.text);
    if (ok) {
        const MapChecks checks = checkMap(entry.map.map, WarehouseScenario(), robots);
        drawMap(entry.map.map,
                fitMap(entry.map.map, {picture.x + 12, picture.y + 12, picture.width - 24,
                                       picture.height - 24}),
                theme, checks.cutOff);
        const std::string size = sizeOf(entry.map.map);
        drawText(size, {right + width - measureText(size, TextStyle::Body).x, y}, TextStyle::Body,
                 theme.textMuted);
        drawChecks(checks.list, {right, y + 32, width, 0}, theme);
    } else {
        const std::string text = "No map to show";
        const Vector2 size = measureText(text, TextStyle::Body);
        drawText(text, {picture.x + (picture.width - size.x) / 2,
                        picture.y + (picture.height - size.y) / 2}, TextStyle::Body, theme.textMuted);
        drawChecks({{Check::Level::Error, entry.map.error}}, {right, y + 32, width, 0}, theme);
    }

    const float buttons = bottom - kButton;
    const Rectangle openBox{right + width - 170, buttons, 170, kButton};
    const Rectangle cancel{openBox.x - 108, buttons, 100, kButton};
    const bool pressed = widgets_.button(openBox, "Open in editor", ok) ||
                         (!underCard && IsKeyPressed(KEY_ENTER));
    if (pressed && ok) {
        open_ = false;
        return entry;  // a copy; the list stays as it is
    }
    if (widgets_.button(cancel, "Cancel") || (!underCard && IsKeyPressed(KEY_ESCAPE))) {
        open_ = false;
    }
    return std::nullopt;
}

void OpenDialog::drawTiles(Rectangle area) {
    const Theme& t = widgets_.theme();
    const int lastFirstRow = std::max(0, rowsOf(entries_.size()) - rows_);
    if (CheckCollisionPointRec(mousePosition(), area)) {
        const float wheel = GetMouseWheelMove();
        // One row per notch. A touchpad sends many small ones; each still counts as a row at most.
        firstRow_ -= wheel > 0 ? 1 : wheel < 0 ? -1 : 0;
    }
    firstRow_ = std::clamp(firstRow_, 0, lastFirstRow);

    const float bar = lastFirstRow > 0 ? 14.0f : 0.0f;  // room for the scroll bar
    const float width = (area.width - bar - kTileGap) / kColumns;
    const auto first = static_cast<std::size_t>(firstRow_ * kColumns);
    for (std::size_t i = first; i < entries_.size() && i < first + static_cast<std::size_t>(rows_ * kColumns); ++i) {
        const auto place = static_cast<int>(i - first);
        const Rectangle tile{area.x + static_cast<float>(place % kColumns) * (width + kTileGap),
                             area.y + static_cast<float>(place / kColumns) * (kTile + kTileGap),
                             width, kTile};
        const OpenedMap& map = entries_[i].map;
        DrawRectangleRounded(tile, 0.05f, 6, widgets_.hovered(tile) ? t.controlHover : t.control);
        if (i == chosen_) {
            DrawRectangleRoundedLinesEx(tile, 0.05f, 6, 2, t.accent);
        }
        const float textY = tile.y + tile.height - 28;
        std::string note = "can't open";
        if (map.ok()) {
            note = sizeOf(map.map);
            drawMap(map.map, fitMap(map.map, {tile.x + 10, tile.y + 10, width - 20, kTile - 46}), t);
        }
        const float noteWidth = measureText(note, TextStyle::Small).x;
        drawText(note, {tile.x + width - 12 - noteWidth, textY}, TextStyle::Small, t.textMuted);
        drawText(shortenText(map.name, TextStyle::Small, width - 36 - noteWidth),
                 {tile.x + 12, textY}, TextStyle::Small, t.text);
        if (widgets_.clicked(tile)) {
            chosen_ = i;
        }
    }
    if (lastFirstRow > 0) {
        const Rectangle track{area.x + area.width - 6, area.y, 6, area.height};
        const float knob = track.height * static_cast<float>(rows_) / static_cast<float>(lastFirstRow + rows_);
        const float at = (track.height - knob) * static_cast<float>(firstRow_) /
                         static_cast<float>(lastFirstRow);
        DrawRectangleRounded(track, 1, 6, t.track);
        DrawRectangleRounded({track.x, track.y + at, track.width, knob}, 1, 6, t.textMuted);
    }
}

// In the browser a button for its file window; on the desktop only a place to drop a file.
void OpenDialog::drawBrowse(Rectangle area) {
    const Theme& t = widgets_.theme();
    const bool over = kInBrowser && widgets_.hovered(area);
    DrawRectangleRounded(area, 0.08f, 6, over ? t.controlHover : t.card);
    DrawRectangleRoundedLinesEx(area, 0.08f, 6, 2, over ? t.accent : Fade(t.textMuted, 0.5f));
    const std::string text =
        kInBrowser ? "Drop a .txt map here, or click to browse" : "Or drop a .txt map here";
    const Vector2 size = measureText(text, TextStyle::Body);
    drawText(text, {area.x + (area.width - size.x) / 2, area.y + (area.height - size.y) / 2},
             TextStyle::Body, t.text);
    if (kInBrowser && widgets_.clicked(area)) {
        askForFile();
    }
}

}  // namespace ff::editor
