#pragma once

#include <string>

#include "raylib.h"
#include "render/theme.hpp"

// Small things both pages of the Analytics tab are made of.
namespace ff {

constexpr float kCardGap = 12;  // between cards
constexpr float kCardPadX = 14;     // inside a card
constexpr float kCardPadY = 12;

void drawCard(Rectangle box, const Theme& theme);
// A card with a title. Returns the space under the title.
Rectangle drawTitledCard(Rectangle box, const Theme& theme, const std::string& title);
// Small grey text that ends at the card's right edge, on the title's line.
void drawCardHint(Rectangle box, const Theme& theme, const std::string& hint);

std::string wholeNumber(double value);
std::string oneDecimal(double value);

}  // namespace ff
