#pragma once

namespace ff {

// Full screen on the monitor the window is on, and back to the size it had. In the browser only
// call it right after a click: a page may not go full screen by itself.
void toggleFullScreen();
bool isFullScreen();

// Call once per frame: finishes what toggleFullScreen() had to put off.
void finishFullScreen();

// Call once, right after the window opens: no shadow around it, so none can stay behind on the
// screen under WSL.
void removeWindowShadow();

}  // namespace ff
