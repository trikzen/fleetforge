#include "render/text.hpp"

#include <array>

namespace ff {

namespace {

struct LoadedStyle {
    const char* file;
    int size;  // pixels from the top of the tallest letter to the bottom of the lowest, plus the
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

const LoadedStyle& styleOf(TextStyle style) {
    return styles[static_cast<std::size_t>(style)];
}

Font fontOf(const LoadedStyle& s) {
    return s.loaded ? s.font : GetFontDefault();
}

}  // namespace

void loadFonts() {
    for (LoadedStyle& s : styles) {
        if (FileExists(s.file)) {
            // nullptr, 0: the usual 95 letters, digits and signs (ASCII 32 to 126).
            s.font = LoadFontEx(s.file, s.size, nullptr, 0);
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

void drawText(const std::string& text, Vector2 at, TextStyle style, Color colour) {
    const LoadedStyle& s = styleOf(style);
    // Whole pixels: text between two pixels comes out blurred.
    DrawTextEx(fontOf(s), text.c_str(), {static_cast<float>(static_cast<int>(at.x)),
                                         static_cast<float>(static_cast<int>(at.y))},
               static_cast<float>(s.size), 0, colour);
}

Vector2 measureText(const std::string& text, TextStyle style) {
    const LoadedStyle& s = styleOf(style);
    return MeasureTextEx(fontOf(s), text.c_str(), static_cast<float>(s.size), 0);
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
