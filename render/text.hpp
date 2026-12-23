#pragma once

#include <string>

#include "raylib.h"

namespace ff {

// The text styles of the app, all in JetBrains Mono (assets/fonts, SIL Open Font License).
// Each style is loaded at exactly the size it gets on the screen, so letters stay sharp instead
// of being stretched.
enum class TextStyle {
    Body,    // labels and buttons
    Small,   // card titles, key badges, hints, the legend
    Strong,  // numbers next to labels, counters
    Title,   // "FleetForge" in the top bar
};

// Call once after the window is open, and unloadFonts() before it closes. Without the font
// files (run from the wrong folder) the text falls back to raylib's own font.
void loadFonts();
void unloadFonts();
// Loads the fonts again, for this many real pixels per layout pixel (see screen_scale.hpp).
void reloadFonts(float scale);
// The number of real pixels per layout pixel now, to put letters on whole ones.
void setTextScale(float scale);

void drawText(const std::string& text, Vector2 at, TextStyle style, Color colour);
Vector2 measureText(const std::string& text, TextStyle style);
// The text itself if it fits in `width`, or else its beginning and "..".
std::string shortenText(const std::string& text, TextStyle style, float width);

}  // namespace ff
