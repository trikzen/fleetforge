#include "apps/app/setting_rows.hpp"

namespace ff {

namespace {

constexpr float kCardPad = 16;  // inside a card
constexpr float kRowGap = 12;   // between the rows of a card
constexpr float kIndent = 12;   // sub-settings, under the switch they belong to
constexpr float kLabelsEnd = 112;  // of labels with their control on the same line, so those line up

}  // namespace

void drawMiddle(const std::string& text, float x, float middle, TextStyle style, Color colour) {
    drawText(text, {x, middle - measureText(text, style).y / 2}, style, colour);
}

Card::Card(Widgets& widgets, Rectangle area, bool measuring)
    : w_(widgets), x_(area.x + kCardPad), y_(area.y + kCardPad),
      width_(area.width - 2 * kCardPad), measuring_(measuring) {}

float Card::height(float top) const { return y_ - top - kRowGap + kCardPad; }

void Card::title(const std::string& text) {
    if (!measuring_) {
        drawText(text, {x_, y_}, TextStyle::Small, w_.theme().textMuted);
    }
    y_ += 18 + kRowGap;
}

double Card::slider(const std::string& label, const std::string& value, int id, double current,
                    double min, double max) {
    labelRow(label, value);
    const Rectangle box{x_, y_, width_, 18};
    y_ += 18 + kRowGap;
    return measuring_ ? current : w_.slider(id, box, current, min, max);
}

int Card::choice(const std::string& label, const std::vector<std::string>& names, int current) {
    labelRow(label);
    const Rectangle box{x_, y_, width_, kButtonHeight};
    y_ += kButtonHeight + kRowGap;
    return measuring_ ? current : w_.choice(box, names, current);
}

bool Card::toggle(const std::string& label, bool on, const std::string& info) {
    constexpr float kHeight = 26;
    constexpr float kSwitchWidth = 44;
    const Rectangle box{x_ + width_ - kSwitchWidth, y_ + 2, kSwitchWidth, kHeight - 4};
    if (!measuring_) {
        drawMiddle(label, x_, y_ + kHeight / 2, TextStyle::Body, w_.theme().text);
        if (!info.empty()) {
            constexpr float kInfoGap = 16;  // to the middle of the "i"
            w_.info({x_ + measureText(label, TextStyle::Body).x + kInfoGap, y_ + kHeight / 2}, info);
        }
        on = w_.toggle(box, on);
    }
    y_ += kHeight + kRowGap;
    return on;
}

double Card::subSlider(const std::string& label, const std::string& value, int id, double current,
                       double min, double max, bool parentOn) {
    constexpr float kHeight = 24;
    constexpr float kLabelWidth = 72;
    constexpr float kValueWidth = 60;
    const float left = x_ + kIndent;
    const bool under = measureText(label, TextStyle::Body).x > kLabelWidth;
    const float height = under ? 2 * kHeight : kHeight;
    const Rectangle box = under ? Rectangle{left + 8, y_ + kHeight + 2, width_ - kIndent - 16, kHeight - 4}
                                : Rectangle{left + kLabelWidth, y_ + 2,
                                            width_ - kIndent - kLabelWidth - kValueWidth, kHeight - 4};
    if (!measuring_) {
        const Theme& t = w_.theme();
        DrawRectangleRec({x_ + 2, y_ - 4, 2, height + 8}, t.line);
        const Color colour = parentOn ? t.textMuted : Fade(t.textMuted, 0.5f);
        drawMiddle(label, left, y_ + kHeight / 2, TextStyle::Body, colour);
        const Vector2 size = measureText(value, TextStyle::Strong);
        drawMiddle(value, x_ + width_ - size.x, y_ + kHeight / 2, TextStyle::Strong,
                   parentOn ? t.text : colour);
        current = w_.slider(id, box, current, min, max);
    }
    y_ += height + kRowGap;
    return current;
}

int Card::subChoice(const std::string& label, const std::vector<std::string>& names, int current,
                    bool parentOn) {
    return choiceRow(label, names, current, kIndent, parentOn);
}

int Card::inlineChoice(const std::string& label, const std::vector<std::string>& names, int current,
                       bool enabled) {
    return choiceRow(label, names, current, 0, enabled);
}

double Card::inlineSlider(const std::string& label, const std::string& value, int id, double current,
                          double min, double max, bool enabled) {
    constexpr float kHeight = 26;
    constexpr float kKnob = 8;         // it sticks out this far at both ends
    constexpr float kValueWidth = 52;  // "100%", and room before it
    constexpr float kLeastTrack = 80;
    const bool under = width_ - kLabelsEnd - kValueWidth - 2 * kKnob < kLeastTrack;
    const float left = x_ + (under ? 0 : kLabelsEnd) + kKnob;
    const float right = x_ + width_ - (under ? 0 : kValueWidth) - kKnob;
    const float top = under ? y_ + kHeight : y_;
    if (!measuring_) {
        const Theme& t = w_.theme();
        const Color colour = enabled ? t.text : Fade(t.text, 0.5f);
        drawMiddle(label, x_, y_ + kHeight / 2, TextStyle::Body, colour);
        const Vector2 size = measureText(value, TextStyle::Strong);
        drawMiddle(value, x_ + width_ - size.x, y_ + kHeight / 2, TextStyle::Strong, colour);
        const Rectangle box{left, top + 3, right - left, kHeight - 6};
        current = w_.slider(id, box, current, min, max);
        if (!enabled) {
            DrawRectangleRec({box.x - kKnob, box.y, box.width + 2 * kKnob, box.height},
                             Fade(t.card, 0.5f));
        }
    }
    y_ += (under ? 2 * kHeight : kHeight) + kRowGap;
    return current;
}

bool Card::button(const std::string& text, void (*icon)(Vector2 at, Color colour)) {
    const Rectangle box{x_, y_, width_, kButtonHeight};
    y_ += kButtonHeight + kRowGap;
    if (measuring_) {
        return false;
    }
    const std::string shown = icon ? "   " + text : text;  // room for the icon
    const bool pressed = w_.button(box, shown);
    if (icon) {
        const float textWidth = measureText(shown, TextStyle::Body).x;
        icon({box.x + (box.width - textWidth) / 2 + 7, box.y + box.height / 2},
             w_.theme().text);
    }
    return pressed;
}

void Card::hint(const std::string& text) {
    constexpr float kLine = 16;
    for (const std::string& line : wrapText(text, TextStyle::Small, width_)) {
        if (!measuring_) {
            drawText(line, {x_, y_ - kRowGap / 2}, TextStyle::Small, w_.theme().textMuted);
        }
        y_ += kLine;
    }
    y_ += kRowGap / 2;
}

Rectangle Card::reserve(float height) {
    const Rectangle box{x_, y_, width_, height};
    y_ += height + kRowGap;
    return box;
}

int Card::choiceRow(const std::string& label, const std::vector<std::string>& names, int current,
                    float indent, bool enabled) {
    constexpr float kLeastChoice = 46;  // with less, "Night" touches the edges
    const bool under = width_ - kLabelsEnd < kLeastChoice * static_cast<float>(names.size());
    const float labelHeight = under ? 24.0f : kButtonHeight;
    const float height = under ? labelHeight + kButtonHeight : kButtonHeight;
    const float left = under ? x_ + indent : x_ + kLabelsEnd;  // of the choices
    const Rectangle box{left, y_ + height - kButtonHeight, x_ + width_ - left, kButtonHeight};
    if (!measuring_) {
        const Theme& t = w_.theme();
        const Color colour = indent > 0 ? t.textMuted : t.text;
        if (indent > 0) {
            DrawRectangleRec({x_ + 2, y_ - 2, 2, height + 4}, t.line);
        }
        drawMiddle(label, x_ + indent, y_ + labelHeight / 2, TextStyle::Body,
                   enabled ? colour : Fade(colour, 0.5f));
        current = w_.choice(box, names, current);
        if (!enabled) {
            DrawRectangleRec(box, Fade(t.card, 0.5f));
        }
    }
    y_ += height + kRowGap;
    return current;
}

void Card::labelRow(const std::string& label, const std::string& value) {
    if (!measuring_) {
        const Theme& t = w_.theme();
        drawText(label, {x_, y_}, TextStyle::Body, t.text);
        if (!value.empty()) {
            const Vector2 size = measureText(value, TextStyle::Strong);
            drawText(value, {x_ + width_ - size.x, y_}, TextStyle::Strong, t.text);
        }
    }
    y_ += 22 + kLabelGap;
}

}  // namespace ff
