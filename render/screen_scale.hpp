#pragma once

namespace ff {

// High-resolution screens. Everything in the app is placed in layout pixels (1360x880), but
// the screen may use two real pixels for each of those (200% scaling in Windows). Drawing in
// layout pixels and letting the screen stretch the picture makes it blurry, so instead the
// picture is made as big as it is on the screen, and the drawing is enlarged to fill it.

// Call at the start of each frame, before drawing. Finds out how many real pixels there are per
// layout pixel (it changes when the window moves to another monitor or the browser zooms),
// and resizes the picture and reloads the fonts if that changed.
void updateScreenScale(int layoutWidth, int layoutHeight);

// Between these two, drawing in layout pixels fills the whole picture.
void beginScaledDrawing();
void endScaledDrawing();

}  // namespace ff
