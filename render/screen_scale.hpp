#pragma once

#include "raylib.h"

namespace ff {

// Everything in the app is placed in layout pixels. How many real pixels one of those is, the scale,
// is chosen by the app (apps/app/ui_layout.hpp), from what this says about the window. The picture is
// always made with all of the screen's real pixels, because a small one that gets stretched is blurry.

struct Picture {
    float width = 0;  // of the window, in real pixels. 0 while it is minimized or not there yet
    float height = 0;
    float pixelRatio = 1;       // the screen's own scaling, 2 at 200%, times the browser's zoom
    float usualPixelRatio = 1;  // without the zoom since the page was opened
};

// Call at the start of each frame, before drawing.
Picture currentPicture();
// Then this. Returns the size of the window in layout pixels.
Vector2 updateScreenScale(const Picture& picture, float scale);

// Between these two, drawing in layout pixels fills the whole picture.
void beginScaledDrawing();
void endScaledDrawing();

// The same area in the real pixels of the picture, for drawing without the two above.
Rectangle realPixels(Rectangle area);

// Where the mouse is, in layout pixels. Use this, not raylib's GetMousePosition().
Vector2 mousePosition();

// While true, mousePosition() is far outside the window, so nothing sees the mouse over it. For
// drawing a page that something else lies over: then nothing there lights up or can be clicked.
void hideMouse(bool hidden);
bool mouseHidden();

// Between these two, nothing is drawn outside `area` (in layout pixels).
void beginClip(Rectangle area);
void endClip();

}  // namespace ff
