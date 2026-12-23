#include "render/text.hpp"

#include <array>
#include <cmath>

namespace ff {

namespace {

struct LoadedStyle {
    const char* file;
    int size;  // layout pixels from the top of the tallest letter to the bottom of the lowest, plus the
               // font's own spacing; the letters themselves come out about 0.6 of this tall
    Font font;
    bool loaded;
};

// Indexed by TextStyle. A plain global: fonts belong to the one window, like raylib's own state.
std::array<LoadedStyle, 4> styles = {{
    {"assets/fonts/JetBrainsMono-Regular.ttf", 18, {}, false},
    {"assets/fonts/JetBrainsMono-Regular.ttf", 16, {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 18, {}, false},
    {"assets/fonts/JetBrainsMono-SemiBold.ttf", 28, {}, false},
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

// The nearest place that is a whole real pixel: text between two pixels comes out blurred.
float onPixel(float at) { return std::round(at * textScale) / textScale; }

}  // namespace

void loadFonts() {
    for (LoadedStyle& s : styles) {
        if (FileExists(s.file)) {
            // nullptr, 0: the usual 95 letters, digits and signs (ASCII 32 to 126).
            s.font = LoadFontEx(s.file, static_cast<int>(std::lround(s.size * fontScale)), nullptr, 0);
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

void drawText(const std::string& text, Vector2 at, TextStyle style, Color colour) {
    const LoadedStyle& s = styleOf(style);
    DrawTextEx(fontOf(s), text.c_str(), {onPixel(at.x), onPixel(at.y)}, drawnSize(s), 0, colour);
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

}  // namespace ff
