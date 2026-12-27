#include "render/screen_scale.hpp"

#include <algorithm>
#include <cmath>

#include "render/text.hpp"
#include "rlgl.h"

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
bool hidden = false;  // the mouse

// Up to a whole pixel, so there is no gap at the edge. A hair less first: 1360.0001 is 1360.
float wholePixels(float size) { return std::ceil(size - 0.01f); }

}  // namespace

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

    // A browser doesn't say how much of the ratio is zoom. But the size of the screen in normal
    // pixels stays the same when you zoom, so if only the ratio changes, that was the zoom. (Where
    // it does change, as in some browsers, the text just grows a bit less with the first steps.)
    static double screenWidth = 0;
    static double usual = 1;
    const double screenNow = EM_ASM_DOUBLE({ return window.screen.width; });
    if (screenNow != screenWidth) {  // the first frame, or the window went to another screen
        screenWidth = screenNow;
        usual = dpi;
    }
    return {static_cast<float>(width), static_cast<float>(height), static_cast<float>(dpi),
            static_cast<float>(usual)};
}
#else
// With FLAG_WINDOW_HIGHDPI raylib gives the window all of the screen's pixels by itself.
Picture currentPicture() {
    const float ratio = std::max(1.0f, GetWindowScaleDPI().x);
    return {static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight()), ratio, ratio};
}
#endif

Vector2 updateScreenScale(const Picture& picture, float wanted) {
    if (picture.width <= 0 || picture.height <= 0) {
        return layoutSize;  // the page is still being laid out, or the window is minimized
    }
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
#if defined(__EMSCRIPTEN__)
    // The browser lays the canvas over the page, and see-through things such as shadows and the
    // edges of letters would let the page show through. So nothing drawn may change the
    // canvas's own alpha: it stays solid, as ClearBackground() left it.
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, false);
#endif
    Camera2D camera{};
    camera.zoom = scale;
    BeginMode2D(camera);
}

void endScaledDrawing() {
    EndMode2D();
#if defined(__EMSCRIPTEN__)
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, true);
#endif
}

Rectangle realPixels(Rectangle area) {
    // Rounded edge by edge, so two areas next to each other have no gap between them.
    const float left = std::round(area.x * scale);
    const float top = std::round(area.y * scale);
    return {left, top, std::round((area.x + area.width) * scale) - left,
            std::round((area.y + area.height) * scale) - top};
}

void hideMouse(bool hide) { hidden = hide; }
bool mouseHidden() { return hidden; }

void beginClip(Rectangle area) {
    // raylib wants its own window pixels here, and with the high-DPI flag it makes those real ones
    // itself. Outwards to whole pixels, so nothing at the edge is lost.
    const float raylibs = IsWindowState(FLAG_WINDOW_HIGHDPI) ? GetWindowScaleDPI().x : 1.0f;
    const float times = scale / raylibs;
    const int left = static_cast<int>(std::floor(area.x * times));
    const int top = static_cast<int>(std::floor(area.y * times));
    BeginScissorMode(left, top, static_cast<int>(std::ceil((area.x + area.width) * times)) - left,
                     static_cast<int>(std::ceil((area.y + area.height) * times)) - top);
}

void endClip() { EndScissorMode(); }

Vector2 mousePosition() {
    if (hidden) {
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
