#include "render/text.hpp"

#include <sstream>
#include <vector>
#include <array>
#include <cmath>
#include <cstddef>

namespace ff {

namespace {

struct LoadedStyle {
    const char* file;
    int size;  // layout pixels from the top of the tallest letter to the bottom of the lowest, plus the
               // font's own spacing; the letters themselves come out about 0.6 of this tall
    const char* letters;  // the ones to load, or nullptr for all 95
    Font font;
    bool loaded;
};

// Indexed by TextStyle. A plain global: fonts belong to the one window, like raylib's own state.
std::array<LoadedStyle, 10> styles = {{
    {"assets/fonts/JetBrainsMono-Regular.ttf", 18, nullptr, {}, false},
    {"assets/fonts/JetBrainsMono-Regular.ttf", 16, nullptr, {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 18, nullptr, {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 28, nullptr, {}, false},
    {"assets/fonts/JetBrainsMono-Bold.ttf", 28, "Welcome to FleetForge", {}, false},
    // On the welcome screen: 40, 30, 18, 24 and 15 pixels, as a design program or CSS counts them.
    // That leaves out the font's own spacing, which makes these numbers 1.32 times as big.
    {"assets/fonts/JetBrainsMono-Bold.ttf", 53, "Welcome to FleetForge", {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 40, "Choose your scenario", {}, false},
    {"assets/fonts/JetBrainsMono-Regular.ttf", 24, nullptr, {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 32, "WarehouseDrones", {}, false},
    {"assets/fonts/JetBrainsMono-Regular.ttf", 20, nullptr, {}, false},
}};

float textScale = 1;  // real pixels per layout pixel
float fontScale = 1;  // what the fonts were loaded for: the same, except while the window is resized

const LoadedStyle& styleOf(TextStyle style) {
    return styles[static_cast<std::size_t>(style)];
}

Font fontOf(const LoadedStyle& s) {
    return s.loaded ? s.font : GetFontDefault();
}

// The size to ask raylib for, in layout pixels. Fonts are loaded at a whole number of real
// pixels; asking for exactly that size means no letter is stretched, not even by half a pixel.
float drawnSize(const LoadedStyle& s) {
    return s.loaded ? static_cast<float>(s.font.baseSize) / fontScale
                    : static_cast<float>(s.size);
}

}  // namespace

void loadFonts() {
    for (LoadedStyle& s : styles) {
        if (FileExists(s.file)) {
            // nullptr, 0: the usual 95 letters, digits and signs (ASCII 32 to 126). The big styles
            // only need a few, and loading all of them at that size would take long.
            int count = 0;
            int* letters = s.letters != nullptr ? LoadCodepoints(s.letters, &count) : nullptr;
            s.font = LoadFontEx(s.file, static_cast<int>(std::lround(s.size * fontScale)), letters,
                                count);
            if (letters != nullptr) {
                UnloadCodepoints(letters);
            }
            s.loaded = s.font.texture.id != 0;
        }
    }
}

void unloadFonts() {
    for (LoadedStyle& s : styles) {
        if (s.loaded) {
            UnloadFont(s.font);
            s.loaded = false;
        }
    }
}

void reloadFonts(float scale) {
    unloadFonts();
    fontScale = scale;
    loadFonts();
}

void setTextScale(float scale) { textScale = scale; }

float textSize(TextStyle style) { return drawnSize(styleOf(style)); }

float realPixel() { return 1 / textScale; }

// Text between two pixels comes out blurred.
Vector2 onPixel(Vector2 at) {
    return {std::round(at.x * textScale) / textScale, std::round(at.y * textScale) / textScale};
}

void drawText(const std::string& text, Vector2 at, TextStyle style, Color colour) {
    const LoadedStyle& s = styleOf(style);
    DrawTextEx(fontOf(s), text.c_str(), onPixel(at), drawnSize(s), 0, colour);
}

Vector2 measureText(const std::string& text, TextStyle style) {
    const LoadedStyle& s = styleOf(style);
    return MeasureTextEx(fontOf(s), text.c_str(), drawnSize(s), 0);
}

std::string shortenText(const std::string& text, TextStyle style, float width) {
    std::string shown = text;
    std::size_t letters = text.size();
    while (letters > 0 && measureText(shown, style).x > width) {
        shown = text.substr(0, --letters) + "..";
    }
    return shown;
}

std::vector<std::string> wrapText(const std::string& text, TextStyle style, float width) {
    std::vector<std::string> lines(1);
    std::istringstream words(text);
    std::string word;
    while (words >> word) {  // reads up to the next space
        const std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
        if (lines.back().empty() || measureText(longer, style).x <= width) {
            lines.back() = longer;
        } else {
            lines.push_back(word);
        }
    }
    return lines;
}

}  // namespace ff
