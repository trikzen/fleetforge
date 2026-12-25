#pragma once

#include "raylib.h"

namespace ff {

// Everything in the app is placed in layout pixels. How many real pixels one of those is, and how
// many fit in the window, depends on the screen and on the size of the window:
//  - A high-resolution screen has two real pixels for each (200% scaling in Windows). The picture
//    is made with all of the real ones, because a small one that gets stretched is blurry.
//  - A bigger window has more layout pixels: everything keeps its size, and there is more room.
//  - A window too small for the smallest layout makes everything smaller, so nothing is cut off.

// Call at the start of each frame, before drawing. Returns the size of the window in layout
// pixels, never less than the smallest layout given.
Vector2 updateScreenScale(int smallestWidth, int smallestHeight);

// Between these two, drawing in layout pixels fills the whole picture.
void beginScaledDrawing();
void endScaledDrawing();

// Where the mouse is, in layout pixels. Use this, not raylib's GetMousePosition().
Vector2 mousePosition();

// While true, mousePosition() is far outside the window, so nothing sees the mouse over it. For
// drawing a page that something else lies over: then nothing there lights up or can be clicked.
void hideMouse(bool hidden);

}  // namespace ff
