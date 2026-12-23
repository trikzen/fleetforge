#include "apps/app/widgets.hpp"

#include <algorithm>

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
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        dragging_ = -1;  // let go: no slider follows the mouse any more
    }
}

bool Widgets::hovered(Rectangle box) const {
    return !blocked_ && dragging_ == -1 && CheckCollisionPointRec(GetMousePosition(), box);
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
        const float share = std::clamp((GetMousePosition().x - box.x) / box.width, 0.0f, 1.0f);
        value = min + share * (max - min);
    }
    const float share = max > min ? static_cast<float>((value - min) / (max - min)) : 0;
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

void Widgets::keyBadge(Vector2 topRight, const std::string& key) {
    const Vector2 size = measureText(key, TextStyle::Small);
    const Rectangle box{topRight.x - size.x - 10, topRight.y, size.x + 10, 22};
    DrawRectangleRoundedLinesEx(box, 0.25f, kSegments, 1, theme_->line);
    drawCentred(key, box, TextStyle::Small, theme_->textMuted);
}

}  // namespace ff
