#pragma once

namespace ff {

// Full screen on the monitor the window is on, and back to the size it had. In the browser only
// call it right after a click: a page may not go full screen by itself.
void toggleFullScreen();
bool isFullScreen();

}  // namespace ff
