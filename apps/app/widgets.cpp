#include "apps/app/widgets.hpp"

#include <algorithm>
#include <cmath>

#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kRoundness = 0.2f;  // corner radius, as a share of the shorter side
constexpr int kSegments = 6;        // how many little lines draw each rounded corner

// Centres a text in a box.
void drawCentred(const std::string& text, Rectangle box, TextStyle style, Color colour) {
    const Vector2 size = measureText(text, style);
    drawText(text, {box.x + (box.width - size.x) / 2, box.y + (box.height - size.y) / 2}, style,
             colour);
}

}  // namespace

void Widgets::begin(const Theme& theme, bool blocked) {
    theme_ = &theme;
    blocked_ = blocked;
    tip_.clear();
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        dragging_ = -1;  // let go: no slider follows the mouse any more
    }
}

bool Widgets::hovered(Rectangle box) const {
    return !blocked_ && dragging_ == -1 && CheckCollisionPointRec(mousePosition(), box);
}

bool Widgets::clicked(Rectangle box) const {
    return hovered(box) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool Widgets::button(Rectangle box, const std::string& text, bool chosen) {
    const Color fill = chosen ? theme_->accent : hovered(box) ? theme_->controlHover : theme_->control;
    DrawRectangleRounded(box, kRoundness, kSegments, fill);
    drawCentred(text, box, TextStyle::Body, chosen ? theme_->accentText : theme_->text);
    return clicked(box);
}

bool Widgets::tab(Rectangle box, const std::string& text, bool open) {
    constexpr float kUnderline = 3;
    drawCentred(text, box, TextStyle::Body,
                open || hovered(box) ? theme_->text : theme_->textMuted);
    if (open) {
        DrawRectangleRec({box.x, box.y + box.height - kUnderline, box.width, kUnderline},
                         theme_->accent);
    }
    return clicked(box);
}

void Widgets::tickBox(Rectangle box, bool on, Color colour) const {
    if (!on) {
        DrawRectangleRoundedLinesEx(box, kRoundness, kSegments, 2, theme_->textMuted);
        return;
    }
    DrawRectangleRounded(box, kRoundness, kSegments, colour);
    const auto at = [&](float x, float y) {
        return Vector2{box.x + x * box.width, box.y + y * box.height};
    };
    DrawLineEx(at(0.25f, 0.5f), at(0.45f, 0.7f), 2, WHITE);
    DrawLineEx(at(0.45f, 0.7f), at(0.78f, 0.3f), 2, WHITE);
}

int Widgets::choice(Rectangle box, const std::vector<std::string>& names, int current) {
    constexpr float kGap = 4;
    const float count = static_cast<float>(names.size());
    const float width = (box.width - kGap * (count - 1)) / count;
    int chosen = current;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const Rectangle one{box.x + static_cast<float>(i) * (width + kGap), box.y, width, box.height};
        if (button(one, names[i], static_cast<int>(i) == current)) {
            chosen = static_cast<int>(i);
        }
    }
    return chosen;
}

bool Widgets::toggle(Rectangle box, bool on) {
    const float r = box.height / 2;
    DrawRectangleRounded(box, 1.0f, kSegments, on ? theme_->accent : theme_->track);
    const float knobX = on ? box.x + box.width - r : box.x + r;
    DrawCircleV({knobX, box.y + r}, r - 3, WHITE);
    return clicked(box) ? !on : on;
}

double Widgets::slider(int id, Rectangle box, double value, double min, double max) {
    // The track is thin, but the whole box takes the mouse, so it is easy to grab.
    if (clicked(box)) {
        dragging_ = id;
    }
    if (dragging_ == id && max > min) {
        const float share = std::clamp((mousePosition().x - box.x) / box.width, 0.0f, 1.0f);
        value = min + share * (max - min);
    }
    // Clamped: a value past the end of the slider keeps the knob at the end instead of drawing
    // it outside the card.
    const float share =
        max > min ? std::clamp(static_cast<float>((value - min) / (max - min)), 0.0f, 1.0f) : 0;
    const float middle = box.y + box.height / 2;
    constexpr float kTrack = 6;
    constexpr float kKnob = 8;
    DrawRectangleRounded({box.x, middle - kTrack / 2, box.width, kTrack}, 1.0f, kSegments,
                         theme_->track);
    DrawRectangleRounded({box.x, middle - kTrack / 2, box.width * share, kTrack}, 1.0f, kSegments,
                         theme_->accent);
    const Vector2 knob{box.x + box.width * share, middle};
    DrawCircleV(knob, kKnob, theme_->accent);
    DrawCircleV(knob, kKnob - 2.5f, WHITE);
    return value;
}

bool Widgets::numberBox(int id, Rectangle box, const std::string& label, std::string& text,
                        int maxDigits) {
    // A lambda without captures turns into a plain function pointer, as in C.
    return textBox(id, box, label, text, maxDigits, [](char c) { return c >= '0' && c <= '9'; });
}

bool Widgets::textBox(int id, Rectangle box, const std::string& label, std::string& text,
                      int maxLength, bool (*allowed)(char c)) {
    bool done = false;
    if (typing_ != id) {
        if (clicked(box)) {
            typing_ = id;
            replaceText_ = true;
        }
    } else {
        // GetCharPressed hands out the characters typed this frame one by one, then 0. What
        // isn't allowed is skipped, so a number box only ever holds a number.
        for (int c = GetCharPressed(); c != 0; c = GetCharPressed()) {
            if (c > 126 || !allowed(static_cast<char>(c))) {  // the font has no letters past 126
                continue;
            }
            if (replaceText_) {
                text.clear();
                replaceText_ = false;
            }
            if (static_cast<int>(text.size()) < maxLength) {
                text += static_cast<char>(c);
            }
        }
        // ...Repeat: held down, it keeps deleting, like in any text box.
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !text.empty()) {
            text.pop_back();
            replaceText_ = false;
        }
        // Not Escape: raylib closes the window on it.
        const bool clickedElsewhere = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                                      !CheckCollisionPointRec(mousePosition(), box);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || clickedElsewhere) {
            typing_ = -1;
            done = true;
        }
    }

    const bool active = typing_ == id;
    DrawRectangleRounded(box, kRoundness, kSegments,
                         active || hovered(box) ? theme_->controlHover : theme_->control);
    if (active) {
        DrawRectangleRoundedLinesEx(box, kRoundness, kSegments, 2, theme_->accent);
    }
    const float x = box.x + 12;
    const float middle = box.y + box.height / 2;
    const Vector2 labelSize = measureText(label, TextStyle::Body);
    drawText(label, {x, middle - labelSize.y / 2}, TextStyle::Body, theme_->textMuted);
    const float textX = x + labelSize.x + 10;
    const Vector2 size = measureText(text, TextStyle::Strong);
    if (active && replaceText_ && !text.empty()) {
        // Marked, like selected text: the next key replaces all of it.
        DrawRectangleRec({textX - 2, middle - size.y / 2 - 1, size.x + 4, size.y + 2},
                         Fade(theme_->accent, 0.35f));
    }
    drawText(text, {textX, middle - size.y / 2}, TextStyle::Strong, theme_->text);
    // A blinking text cursor: on for half a second, off for half a second.
    if (active && static_cast<int>(GetTime() * 2) % 2 == 0) {
        DrawRectangleRec({textX + size.x + 2, middle - 8, 2, 16}, theme_->text);
    }
    return done;
}

void Widgets::info(Vector2 middle, const std::string& text) {
    constexpr float kRadius = 7.5f;
    constexpr float kReach = 11;  // a bit more than the circle, so it is easy to hit
    const bool over = hovered({middle.x - kReach, middle.y - kReach, 2 * kReach, 2 * kReach});
    const Color colour = over ? theme_->accent : theme_->textMuted;
    DrawRing(middle, kRadius - 1.3f, kRadius, 0, 360, 32, colour);
    // Drawn, not a letter: at this size a letter never sits exactly in the middle.
    DrawRectangleRec({middle.x - 0.8f, middle.y - 1.2f, 1.6f, 4.8f}, colour);
    DrawRectangleRec({middle.x - 0.8f, middle.y - 3.8f, 1.6f, 1.6f}, colour);
    if (over) {
        tip_ = text;
        tipAt_ = middle;
    }
}

void Widgets::drawTip(Rectangle inside) {
    if (tip_.empty()) {
        return;
    }
    constexpr float kTextWidth = 260;
    constexpr float kPad = 10;
    constexpr float kLine = 18;
    constexpr float kAway = 14;  // from the middle of the "i"
    const std::vector<std::string> lines = wrapText(tip_, TextStyle::Small, kTextWidth);
    float width = 0;
    for (const std::string& line : lines) {
        width = std::max(width, measureText(line, TextStyle::Small).x);
    }
    Rectangle box{0, 0, width + 2 * kPad, kLine * static_cast<float>(lines.size()) + 2 * kPad - 2};
    // Under the "i", or over it if there is no room.
    box.x = std::round(std::clamp(tipAt_.x - box.width / 2, inside.x + 4,
                                  inside.x + inside.width - box.width - 4));
    box.y = std::round(tipAt_.y + kAway + box.height <= inside.y + inside.height
                           ? tipAt_.y + kAway
                           : tipAt_.y - kAway - box.height);
    DrawRectangleRounded({box.x - 2, box.y, box.width + 4, box.height + 4}, 0.12f, kSegments,
                         Fade(BLACK, 0.12f));
    DrawRectangleRounded(box, 0.12f, kSegments, theme_->control);
    DrawRectangleRoundedLinesEx(box, 0.12f, kSegments, 1, theme_->line);
    float y = box.y + kPad;
    for (const std::string& line : lines) {
        drawText(line, {box.x + kPad, y}, TextStyle::Small, theme_->text);
        y += kLine;
    }
}

void Widgets::keyBadge(Vector2 topRight, const std::string& key) {
    const Vector2 size = measureText(key, TextStyle::Small);
    const Rectangle box{topRight.x - size.x - 10, topRight.y, size.x + 10, 22};
    DrawRectangleRoundedLinesEx(box, 0.25f, kSegments, 1, theme_->line);
    drawCentred(key, box, TextStyle::Small, theme_->textMuted);
}

}  // namespace ff
