#include "editor/ui/map_editor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <utility>
#include <vector>

#include "apps/app/cards.hpp"
#include "editor/core/map_files.hpp"
#include "editor/ui/map_canvas.hpp"
#include "editor/ui/pick_file.hpp"
#include "engine/warehouse_scenario.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff::editor {

namespace {

constexpr float kPanelWidth = 340;
constexpr float kPanelPad = 16;   // round the cards
constexpr float kInnerPad = 16;   // inside a card
constexpr float kTitleRow = 28;
constexpr float kButton = 34;     // height, as on the other pages
constexpr float kMapMargin = 24;
constexpr float kTitleAndPad = 24 + kTitleRow;  // what a card adds to the height of its contents
constexpr float kUnderMap = 40;   // room for the line under the map
constexpr double kMessageSeconds = 8;

enum BoxId { kNameBox };

// The heights of the cards' contents, except the checks: those take what is left.
constexpr float kPaintRow = kButton + 6;
constexpr float kPaintHeight = 6 * kPaintRow - 6;
constexpr float kMapHeight = 3 * kButton + 2 * 8;
constexpr float kLeastChecks = 120;  // about five checks
// From this height on, all cards go under each other.
constexpr float kOneColumn = 2 * kPanelPad + kPaintHeight + kButton + kMapHeight + kLeastChecks +
                             4 * kTitleAndPad + 3 * kCardGap;

struct Paint {
    Cell cell;
    const char* name;
};
constexpr std::array<Paint, 6> kPaints = {{{Cell::Floor, "Floor"},
                                           {Cell::Wall, "Wall"},
                                           {Cell::Shelf, "Shelf"},
                                           {Cell::DropOff, "Packing"},
                                           {Cell::Charger, "Charger"},
                                           {Cell::NoAccess, "No access"}}};
const std::vector<std::string> kToolNames = {"Brush", "Line", "Box", "Fill"};  // as in enum Tool

void drawMiddle(const std::string& text, float x, float middle, TextStyle style, Color colour) {
    drawText(text, {x, middle - measureText(text, style).y / 2}, style, colour);
}

// A card with a small grey title. Returns the space under the title.
Rectangle titledCard(Rectangle box, const Theme& theme, const std::string& title) {
    drawCard(box, theme);
    drawText(title, {box.x + kInnerPad, box.y + 12}, TextStyle::Small, theme.textMuted);
    return {box.x + kInnerPad, box.y + 12 + kTitleRow, box.width - 2 * kInnerPad,
            box.height - 24 - kTitleRow};
}

// An arrow that turns back. Undo points left; redo is its mirror image.
void turnIcon(Vector2 at, Color colour, bool mirrored) {
    const auto point = [&](float x, float y) {
        return Vector2{at.x + (mirrored ? -x : x), at.y + y};
    };
    DrawLineEx(point(-4, -3), point(2, -3), 2, colour);
    DrawLineEx(point(-3, 6), point(2, 6), 2, colour);
    DrawRing(point(2, 1.5f), 3.5f, 5.5f, mirrored ? 90.0f : -90.0f, mirrored ? 270.0f : 90.0f, 16,
             colour);
    const Vector2 tip = point(-9, -3);
    const Vector2 low = point(-3, 1.5f);
    const Vector2 high = point(-3, -7.5f);
    // raylib only draws triangles whose corners go counterclockwise, and a mirror turns that round.
    DrawTriangle(tip, mirrored ? high : low, mirrored ? low : high, colour);
}

}  // namespace

MapEditor::MapEditor(std::string name, Map map, std::string mapFolder)
    : document_(std::move(name), std::move(map)), mapFolder_(std::move(mapFolder)) {}

std::optional<MapToRun> MapEditor::draw(Rectangle bar, Rectangle page, const Theme& theme,
                                        int robots, bool underCard) {
    // Also when it wasn't open yet: dropping a file on the map is a fine way to open one.
    if (const std::optional<std::string> file = takeFile()) {
        document_.endStroke();
        if (!dialog_.isOpen()) {
            dialog_.show({mapFolder_, savedFolder()});
        }
        dialog_.addFile(*file);
    }
    const bool covered = dialog_.isOpen();  // the Open screen lies over the page
    widgets_.begin(theme, covered);
    if (!covered && !widgets_.typing()) {
        handleKeys();
    }

    // In a low window the cards go in two columns, so the checks stay in sight. A map is about as
    // wide as it is high, so there is room next to it then.
    const float panelWidth =
        page.height < kOneColumn ? 2 * kPanelWidth - 2 * kPanelPad + kCardGap : kPanelWidth;
    const Rectangle canvas{page.x, page.y, page.width - panelWidth, page.height};
    const MapLayout layout =
        fitMap(document_.map(), {canvas.x + kMapMargin, canvas.y + kMapMargin,
                                 canvas.width - 2 * kMapMargin,
                                 canvas.height - 2 * kMapMargin - kUnderMap});
    const std::optional<GridPos> hovered =
        covered ? std::nullopt : layout.cellAt(mousePosition(), document_.map());
    if (underCard) {
        document_.endStroke();  // or it would go on to wherever the mouse is once the card is gone
    }
    if (!covered) {
        paint(layout, hovered);
    }
    // After painting, so the checks are about what is on the screen now. Looking at the whole map
    // every frame is little work: it has 2400 cells at most.
    const MapChecks checks = checkMap(document_.map(), WarehouseScenario(), robots);
    drawCanvas(canvas, layout, hovered, checks);
    drawPanel({canvas.x + canvas.width, page.y, panelWidth, page.height}, checks);

    // After the panel: a click on Save or Run also ends typing in the name box, and must use the
    // new name.
    std::optional<MapToRun> run;
    if (!covered && drawBar(bar, checks.canRun())) {
        if (checks.canRun()) {
            run = MapToRun{document_.name(), document_.map()};
        } else {
            say("Fix the red checks first");
        }
    }
    if (dialog_.isOpen()) {
        if (const auto entry = dialog_.draw(page, theme, robots, underCard)) {
            openFrom(*entry);
        }
    }
    return run;
}

// 1 to 6 pick what to paint, Ctrl+Z undoes, Ctrl+Y and Ctrl+Shift+Z do it again.
void MapEditor::handleKeys() {
    const auto pressed = [](int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); };
    // Super is the Command key on a Mac.
    const bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
                         IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
    if (control) {
        const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        if (pressed(KEY_Y) || (shift && pressed(KEY_Z))) {
            document_.redo();
        } else if (pressed(KEY_Z)) {
            document_.undo();
        }
        return;  // Ctrl+1 is the browser's
    }
    for (int i = 0; i < static_cast<int>(kPaints.size()); ++i) {
        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) {
            paint_ = kPaints[static_cast<std::size_t>(i)].cell;
        }
    }
}

// A stroke starts on the map and goes on until the button is let go, also outside the map.
void MapEditor::paint(const MapLayout& layout, std::optional<GridPos> hovered) {
    if (document_.stroking()) {
        const Vector2 mouse = mousePosition();
        const auto cell = [&](float at, int start) {
            return static_cast<int>(std::floor((at - static_cast<float>(start)) /
                                               static_cast<float>(layout.cellSize)));
        };
        document_.dragTo({cell(mouse.x, layout.left), cell(mouse.y, layout.top)});
        if (!IsMouseButtonDown(strokeButton_)) {
            document_.endStroke();
        }
        return;
    }
    if (!hovered) {
        return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        strokeButton_ = MOUSE_BUTTON_LEFT;
        document_.beginStroke(tool_, paint_, *hovered);
    } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        strokeButton_ = MOUSE_BUTTON_RIGHT;
        document_.beginStroke(Tool::Brush, Cell::Floor, *hovered);
    }
}

void MapEditor::drawCanvas(Rectangle area, const MapLayout& layout,
                           std::optional<GridPos> hovered, const MapChecks& checks) const {
    const Theme& t = widgets_.theme();
    const Map& map = document_.map();
    DrawRectangleRec(area, t.background);
    drawMap(map, layout, t, checks.cutOff);

    std::string where = "Right-drag erases to floor";
    if (hovered) {
        const float size = static_cast<float>(layout.cellSize);
        DrawRectangleLinesEx({static_cast<float>(layout.left + hovered->x * layout.cellSize) - 1,
                              static_cast<float>(layout.top + hovered->y * layout.cellSize) - 1,
                              size + 1, size + 1},
                             2, t.text);
        where = "Row " + std::to_string(hovered->y + 1) + ", column " +
                std::to_string(hovered->x + 1);
    }
    const float bottom = static_cast<float>(layout.top + layout.cellSize * map.height());
    drawText(where, {area.x + (area.width - measureText(where, TextStyle::Small).x) / 2, bottom + 16},
             TextStyle::Small, t.textMuted);
}

void MapEditor::drawPanel(Rectangle area, const MapChecks& checks) {
    const Theme& t = widgets_.theme();
    DrawRectangleRec(area, t.panel);
    DrawRectangleRec({area.x, area.y, 1, area.height}, t.line);
    const bool twoColumns = area.width > kPanelWidth;
    const float width = kPanelWidth - 2 * kPanelPad;
    // The checks get the rest of their column, but at least room for the list there is now. If that
    // is more than there is, the panel scrolls.
    const float first = kPaintHeight + kButton + 2 * (kTitleAndPad + kCardGap);
    const float above = kMapHeight + kTitleAndPad + kCardGap + (twoColumns ? 0 : first);
    const float checksHeight =
        std::max(area.height - 2 * kPanelPad - above - kTitleAndPad, checksHeight_);
    const float up = scroll_.begin(
        area, 2 * kPanelPad + std::max(above + kTitleAndPad + checksHeight, first - kCardGap));
    const float top = area.y + kPanelPad - up;
    float x = area.x + kPanelPad;
    float y = top;
    // The next card down, with this much room under its title.
    const auto card = [&](const std::string& title, float height) {
        const Rectangle box{x, y, width, height + kTitleAndPad};
        y += box.height + kCardGap;
        return titledCard(box, t, title);
    };

    const Rectangle paints = card("PAINT", kPaintHeight);
    for (std::size_t i = 0; i < kPaints.size(); ++i) {
        const Rectangle row{paints.x, paints.y + kPaintRow * static_cast<float>(i), paints.width,
                            kButton};
        const bool chosen = kPaints[i].cell == paint_;
        if (widgets_.button(row, "", chosen)) {
            paint_ = kPaints[i].cell;
        }
        // A map of one cell shows exactly what the paint looks like.
        Map sample(1, 1);
        sample.set(0, 0, kPaints[i].cell);
        const Rectangle swatch{row.x + 8, row.y + 6, 22, 22};
        drawMap(sample, fitMap(sample, swatch), t);
        DrawRectangleLinesEx(swatch, 1, t.textMuted);
        const float middle = row.y + row.height / 2;
        drawMiddle(kPaints[i].name, row.x + 42, middle, TextStyle::Body,
                   chosen ? t.accentText : t.text);
        const Rectangle key{row.x + row.width - 30, row.y + 6, 22, 22};
        DrawRectangleRounded(key, 0.25f, 6, t.panel);
        const std::string digit = std::to_string(i + 1);
        drawMiddle(digit, key.x + (key.width - measureText(digit, TextStyle::Small).x) / 2, middle,
                   TextStyle::Small, t.text);
    }

    const Rectangle tools = card("TOOL", kButton);
    tool_ = static_cast<Tool>(widgets_.choice(tools, kToolNames, static_cast<int>(tool_)));

    if (twoColumns) {
        x += width + kCardGap;
        y = top;
    }
    drawNameAndSize(card("MAP", kMapHeight));

    // How high the list is only turns out now; the next frame uses it.
    checksHeight_ = drawChecks(checks.list, card("CHECKS", checksHeight), t);
    scroll_.end(t);
}

void MapEditor::drawNameAndSize(Rectangle area) {
    const Theme& t = widgets_.theme();
    if (!widgets_.typing()) {
        nameText_ = document_.name();
    }
    const Rectangle nameBox{area.x, area.y, area.width, kButton};
    if (widgets_.textBox(kNameBox, nameBox, "Name", nameText_, kMaxNameLength, isNameCharacter) &&
        nameText_.find_first_not_of(' ') != std::string::npos) {  // an empty box keeps the old name
        const std::size_t first = nameText_.find_first_not_of(' ');
        document_.rename(nameText_.substr(first, nameText_.find_last_not_of(' ') - first + 1));
    }

    const auto stepper = [&](const std::string& label, float y, int size, int smallest, int biggest) {
        constexpr float kNumber = 44;
        drawMiddle(label, area.x, y + kButton / 2, TextStyle::Body, t.text);
        const Rectangle more{area.x + area.width - kButton, y, kButton, kButton};
        const Rectangle less{more.x - kNumber - kButton, y, kButton, kButton};
        const std::string number = std::to_string(size);
        drawMiddle(number, more.x - (kNumber + measureText(number, TextStyle::Strong).x) / 2,
                   y + kButton / 2, TextStyle::Strong, t.text);
        if (widgets_.button(less, "-")) {
            size = std::max(smallest, size - 1);
        }
        if (widgets_.button(more, "+")) {
            size = std::min(biggest, size + 1);
        }
        return size;
    };
    const Map& map = document_.map();
    const int width = stepper("Width", area.y + kButton + 8, map.width(), kMinMapSize, kMaxMapWidth);
    const int height =
        stepper("Height", area.y + 2 * (kButton + 8), map.height(), kMinMapSize, kMaxMapHeight);
    document_.resize(width, height);  // does nothing if it is the same size
}

bool MapEditor::drawBar(Rectangle area, bool canRun) {
    const Theme& t = widgets_.theme();
    const float top = area.y + (area.height - kButton) / 2;
    const float middle = area.y + area.height / 2;

    const Rectangle undo{area.x, top, 44, kButton};
    const Rectangle redo{undo.x + undo.width + 8, top, 44, kButton};
    if (widgets_.button(undo, "")) {
        document_.undo();
    }
    if (widgets_.button(redo, "")) {
        document_.redo();
    }
    const auto iconColour = [&](bool on) { return on ? t.text : Fade(t.textMuted, 0.5f); };
    turnIcon({undo.x + 23, middle - 1}, iconColour(document_.canUndo()), false);
    turnIcon({redo.x + 21, middle - 1}, iconColour(document_.canRedo()), true);

    // From the right end inwards.
    const Rectangle run{area.x + area.width - 168, top, 168, kButton};
    const Rectangle saveBox{run.x - 8 - 72, top, 72, kButton};
    const Rectangle openBox{saveBox.x - 8 - 72, top, 72, kButton};
    const bool runPressed = widgets_.button(run, "  Run this map", canRun);
    const Color runColour = canRun ? t.accentText : t.text;
    DrawTriangle({run.x + 14, middle - 6}, {run.x + 14, middle + 6}, {run.x + 24, middle},
                 runColour);
    if (widgets_.button(saveBox, "Save")) {
        save();
    }
    if (widgets_.button(openBox, "Open")) {
        dialog_.show({mapFolder_, savedFolder()});
    }
    if (GetTime() < sayUntil_) {
        const float left = redo.x + redo.width + 16;
        const std::string shown = shortenText(said_, TextStyle::Small, openBox.x - 16 - left);
        drawMiddle(shown, openBox.x - 16 - measureText(shown, TextStyle::Small).x, middle,
                   TextStyle::Small, t.text);
    }
    return runPressed;
}

// A map with red checks can be saved too: you may want to finish it tomorrow.
void MapEditor::save() {
    const std::string name = fileNameFor(document_.name());
    if (kInBrowser) {
        downloadText(name, mapToText(document_.map()));
        say("Downloaded " + name);
        return;
    }
    const std::string path = savedFolder() + "/" + name;
    std::error_code ignored;
    const bool confirmed = replacing_ == path && GetTime() < sayUntil_;
    if (path != file_ && !confirmed && std::filesystem::exists(path, ignored)) {
        replacing_ = path;  // some other map has this name
        say(name + " exists. Save again to replace it");
        return;
    }
    replacing_.clear();
    const std::string error = saveMap(path, document_.map());
    if (error.empty()) {
        file_ = path;
    }
    say(error.empty() ? "Saved " + path : error);
}

void MapEditor::openFrom(const OpenDialog::Entry& entry) {
    document_.replace(entry.map.name, entry.map.map);
    file_ = entry.path;
    replacing_.clear();
    say("Undo brings back the last map");
}

void MapEditor::say(const std::string& text) {
    said_ = text;
    sayUntil_ = GetTime() + kMessageSeconds;
}

}  // namespace ff::editor
