#include "render/screen_scale.hpp"

#include <algorithm>
#include <cmath>

#include "raylib.h"
#include "render/text.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#endif

namespace ff {

namespace {

float scale = 1;

#if defined(__EMSCRIPTEN__)
// The page's CSS decides how wide the canvas looks, in CSS pixels; the device pixel ratio is how
// many real pixels go in one of those.
float wantedScale(int layoutWidth) {
    double cssWidth = 0;
    double cssHeight = 0;
    emscripten_get_element_css_size("#canvas", &cssWidth, &cssHeight);
    const double pixels = std::round(cssWidth * emscripten_get_device_pixel_ratio());
    // 0 while the page is still being laid out.
    return pixels > 0 ? static_cast<float>(pixels / layoutWidth) : scale;
}
#else
// With FLAG_WINDOW_HIGHDPI raylib makes the picture the right size by itself.
float wantedScale(int) { return std::max(1.0f, GetWindowScaleDPI().x); }
#endif

}  // namespace

void updateScreenScale(int layoutWidth, [[maybe_unused]] int layoutHeight) {
    const float wanted = wantedScale(layoutWidth);
    if (wanted == scale) {
        return;
    }
    scale = wanted;
#if defined(__EMSCRIPTEN__)
    // raylib's high-DPI flag does nothing in the browser. This changes the canvas's own pixels,
    // not its size on the page. The mouse is then reported in those pixels: turn it back.
    SetWindowSize(static_cast<int>(std::lround(layoutWidth * scale)),
                  static_cast<int>(std::lround(layoutHeight * scale)));
    SetMouseScale(1 / scale, 1 / scale);
#endif
    setTextScale(scale);
}

void beginScaledDrawing() {
    Camera2D camera{};
    camera.zoom = scale;
    BeginMode2D(camera);
}

void endScaledDrawing() { EndMode2D(); }

}  // namespace ff
