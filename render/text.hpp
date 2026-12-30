#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace ff {

// The text styles of the app, all in JetBrains Mono (assets/fonts, SIL Open Font License).
// Each style is loaded at exactly the size it gets on the screen, so letters stay sharp instead
// of being stretched.
enum class TextStyle {
    Body,    // labels and buttons
    Small,   // card titles, key badges, hints, the legend
    Strong,  // numbers next to labels, counters
    Title,   // big numbers on the Analytics tab, and the title of the Open screen
    // The Bold ones only have the letters of "Welcome to FleetForge": see render/logo.hpp.
    Logo,      // the name in the top bar and on the help card
    BigTitle,  // the welcome screen, from here on
    Heading,
    Lead,      // the line under the title
    CardName,
    CardLine,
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
// How tall a style is, in layout pixels, for things drawn between letters.
float textSize(TextStyle style);
// How big one real pixel is, in layout pixels.
float realPixel();
// The nearest place that is a whole real pixel: where drawText() puts the text.
Vector2 onPixel(Vector2 at);
// The text itself if it fits in `width`, or else its beginning and "..".
std::string shortenText(const std::string& text, TextStyle style, float width);
// The text cut into lines of at most `width`, between words.
std::vector<std::string> wrapText(const std::string& text, TextStyle style, float width);

}  // namespace ff
