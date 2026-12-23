#include "apps/app/cards.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "render/text.hpp"

namespace ff {

void drawCard(Rectangle box, const Theme& theme) {
    constexpr float kRadius = 6;
    const float roundness = 2 * kRadius / std::min(box.width, box.height);  // raylib wants a share
    DrawRectangleRounded(box, roundness, 6, theme.card);
    DrawRectangleRoundedLinesEx(box, roundness, 6, 1, theme.line);
}

Rectangle drawTitledCard(Rectangle box, const Theme& theme, const std::string& title) {
    constexpr float kTitle = 28;
    drawCard(box, theme);
    drawText(title, {box.x + kCardPadX, box.y + kCardPadY}, TextStyle::Strong, theme.text);
    return {box.x + kCardPadX, box.y + kCardPadY + kTitle, box.width - 2 * kCardPadX,
            box.height - 2 * kCardPadY - kTitle};
}

void drawCardHint(Rectangle box, const Theme& theme, const std::string& hint) {
    const float width = measureText(hint, TextStyle::Small).x;
    drawText(hint, {box.x + box.width - kCardPadX - width, box.y + kCardPadY + 1}, TextStyle::Small,
             theme.textMuted);
}

std::string wholeNumber(double value) { return std::to_string(std::lround(value)); }

std::string oneDecimal(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

}  // namespace ff
