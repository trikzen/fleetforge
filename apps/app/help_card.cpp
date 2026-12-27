#include "apps/app/help_card.hpp"

#include <algorithm>
#include <string>

#include "apps/app/cards.hpp"
#include "apps/app/shortcuts.hpp"
#include "apps/app/widgets.hpp"
#include "render/logo.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kWidth = 450;
constexpr float kPad = 20;
constexpr float kLine = 22;       // from one line of text to the next
constexpr float kKeyRow = 26;
constexpr float kKeyColumn = 82;  // room for the widest key badge, "1 to 4"
constexpr float kSectionGap = 14;

// Draws what is on the card, from the top down, and returns where it ends. `wide`: what comes after
// the shortcuts goes to the right of them. With `measuring` it only adds up the heights: the
// background has to be drawn first, and needs to know how high it is.
float contents(Widgets& widgets, float x, float y, bool wide, bool measuring) {
    const float top = y;
    const Theme& t = widgets.theme();
    const auto line = [&](const std::string& text, TextStyle style, Color colour) {
        if (!measuring) {
            drawText(text, {x, y}, style, colour);
        }
        y += kLine;
    };
    const auto keyRow = [&](const std::string& key, const std::string& text) {
        if (!measuring) {
            const float width = measureText(key, TextStyle::Small).x + 10;  // see keyBadge()
            widgets.keyBadge({x + width, y}, key);
            drawText(text, {x + kKeyColumn, y + 2}, TextStyle::Body, t.text);
        }
        y += kKeyRow;
    };
    const auto title = [&](const std::string& text) {
        y += kSectionGap;
        line(text, TextStyle::Small, t.textMuted);
        y += 2;
    };

    if (!measuring) {
        drawLogo({x, y}, TextStyle::Logo, t);
    }
    y += measureLogo(TextStyle::Logo).y + 8;
    line("Warehouse robots plan routes with A* and", TextStyle::Body, t.text);
    line("win orders in an auction.", TextStyle::Body, t.text);

    title("SHORTCUTS");
    for (const Shortcut& shortcut : appShortcuts()) {
        keyRow(shortcut.badge, shortcut.text);
    }
    const float shortcutsEnd = y;
    if (wide) {
        x += kWidth - kPad;
        y = top + measureLogo(TextStyle::Logo).y + 8 + 2 * kLine;  // next to the first title
    }
    title("IN THE 3D VIEW");
    for (const KeyHelp& key : viewKeys()) {
        keyRow(key.badge, key.text);
    }
    title("IN THE MAP EDITOR");
    for (const KeyHelp& key : editorKeys()) {
        keyRow(key.badge, key.text);
    }
    title("TRY THIS");
    line("Click a robot to break it, click again to fix it", TextStyle::Body, t.text);
    line("Drag the edge of the cards for a bigger map", TextStyle::Body, t.text);
    line("Draw your own warehouse in the Map editor", TextStyle::Body, t.text);

    y += kSectionGap;
    line("C++20 and raylib", TextStyle::Small, t.textMuted);
    return std::max(y, shortcutsEnd);
}

}  // namespace

bool HelpCard::draw(Rectangle button, Vector2 window, const Theme& theme) {
    Widgets widgets;
    widgets.begin(theme, false);
    const float top = button.y + button.height + 20;  // just under the top bar
    const float room = window.y - top - 16;
    const auto heightOf = [&](bool wide) {
        return contents(widgets, 0, 0, wide, true) + 2 * kPad - 6;
    };
    const bool wide = heightOf(false) > room;
    const float width = wide ? 2 * kWidth - kPad : kWidth;
    const float height = heightOf(wide);
    // Its right edge is the button's.
    const Rectangle card{button.x + button.width - width, top, width, std::min(height, room)};

    // A soft shadow, so it doesn't look like one of the cards of the page under it.
    for (int i = 1; i <= 4; ++i) {
        const float grow = 3 * static_cast<float>(i);
        DrawRectangleRounded({card.x - grow, card.y - grow + 3, card.width + 2 * grow,
                              card.height + 2 * grow}, 0.05f, 6, Fade(BLACK, 0.025f));
    }
    drawCard(card, theme);
    const float up = scroll_.begin(card, height);
    contents(widgets, card.x + kPad, top + kPad - up, wide, false);
    scroll_.end(theme);

    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
           !CheckCollisionPointRec(mousePosition(), card);
}

}  // namespace ff
