#include "render/screen_scale.hpp"

#include <algorithm>
#include <cmath>

#include "render/text.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

namespace ff {

namespace {

float scale = 1;            // real pixels per layout pixel
Vector2 layoutSize{1, 1};   // the window, in layout pixels

// Loading the fonts takes longer than a frame may, and while you drag the window smaller the
// scale changes every frame. So they are loaded again once it has stayed the same this long;
// until then the old ones are stretched a little.
constexpr int kSteadyFrames = 10;
float fontScale = 1;
int steadyFrames = 0;
bool firstFrame = true;
bool mouseHidden = false;

struct Picture {
    float width = 0;  // in real pixels
    float height = 0;
    float dpi = 1;    // the screen's own scaling: 2 at 200%
};

#if defined(__EMSCRIPTEN__)
// The page's CSS decides how big the canvas looks, in CSS pixels; the device pixel ratio is how
// many real pixels go in one of those. raylib's high-DPI flag does not do this in the browser (and
// is left off there, see main.cpp), so the canvas gets that many pixels here.
Picture currentPicture() {
    double cssWidth = 0;
    double cssHeight = 0;
    emscripten_get_element_css_size("#canvas", &cssWidth, &cssHeight);
    const double dpi = emscripten_get_device_pixel_ratio();
    const int width = static_cast<int>(std::lround(cssWidth * dpi));
    const int height = static_cast<int>(std::lround(cssHeight * dpi));
    if (width > 0 && height > 0 && (width != GetScreenWidth() || height != GetScreenHeight())) {
        SetWindowSize(width, height);
    }
    return {static_cast<float>(width), static_cast<float>(height), static_cast<float>(dpi)};
}
#else
// With FLAG_WINDOW_HIGHDPI raylib gives the window all of the screen's pixels by itself.
Picture currentPicture() {
    return {static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight()),
            std::max(1.0f, GetWindowScaleDPI().x)};
}
#endif

// Up to a whole pixel, so there is no gap at the edge. A hair less first: 1360.0001 is 1360.
float wholePixels(float size) { return std::ceil(size - 0.01f); }

}  // namespace

Vector2 updateScreenScale(int smallestWidth, int smallestHeight) {
    const Picture picture = currentPicture();
    if (picture.width <= 0 || picture.height <= 0) {
        // The page is still being laid out, or the window is minimized.
        return {std::max(layoutSize.x, static_cast<float>(smallestWidth)),
                std::max(layoutSize.y, static_cast<float>(smallestHeight))};
    }
    const float wanted = std::min({picture.dpi, picture.width / static_cast<float>(smallestWidth),
                                   picture.height / static_cast<float>(smallestHeight)});
    steadyFrames = wanted == scale ? steadyFrames + 1 : 0;
    scale = wanted;
    layoutSize = {wholePixels(picture.width / scale), wholePixels(picture.height / scale)};
    if (fontScale != scale && (firstFrame || steadyFrames >= kSteadyFrames)) {
        fontScale = scale;
        reloadFonts(scale);
    }
    setTextScale(scale);
    firstFrame = false;
    return layoutSize;
}

void beginScaledDrawing() {
    Camera2D camera{};
    camera.zoom = scale;
    BeginMode2D(camera);
}

void endScaledDrawing() { EndMode2D(); }

void hideMouse(bool hidden) { mouseHidden = hidden; }

Vector2 mousePosition() {
    if (mouseHidden) {
        return {-10000, -10000};
    }
    // raylib counts the mouse in the same units as its screen size. Those are real pixels on some
    // systems and not on others, so go by the share of the window.
    const Vector2 mouse = GetMousePosition();
    const float perUnit = static_cast<float>(GetRenderWidth()) /
                          (static_cast<float>(std::max(1, GetScreenWidth())) * scale);
    return {mouse.x * perUnit, mouse.y * perUnit};
}

}  // namespace ff
