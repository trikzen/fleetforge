#include "render/full_screen.hpp"

#if defined(__EMSCRIPTEN__)

#include <emscripten/emscripten.h>

// EM_JS: a function written in JavaScript that C++ can call. The page's CSS and screen_scale do
// the rest: a full-screen canvas is as big as the screen, and the app draws at that size.
EM_JS(void, toggleCanvasFullScreen, (), {
    if (document.fullscreenElement) {
        document.exitFullscreen();
    } else {
        // Some browsers refuse; then nothing happens.
        const asked = Module.canvas.requestFullscreen && Module.canvas.requestFullscreen();
        if (asked) asked.catch(() => {});
    }
});
EM_JS(int, canvasIsFullScreen, (), { return document.fullscreenElement ? 1 : 0; });

namespace ff {
void toggleFullScreen() { toggleCanvasFullScreen(); }
bool isFullScreen() { return canvasIsFullScreen() != 0; }
}  // namespace ff

#else

#include <algorithm>

#define GLFW_INCLUDE_NONE  // raylib already has the OpenGL functions
#include <GLFW/glfw3.h>

namespace ff {

namespace {

// Where the window was, to go back to.
struct Place {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};
Place before;

// raylib's ToggleFullscreen() finds the monitor by the window's position. Wayland never tells a
// window its position, so there it picks the wrong one of two. This is GLFW, the library under
// raylib, to do it better.
GLFWmonitor* monitorOf(GLFWwindow* window) {
    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    GLFWmonitor* best = glfwGetPrimaryMonitor();
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
        // What a window does know is its scaling, so take a monitor with the same. Two monitors
        // with the same scaling can't be told apart: then it is the primary one, if that fits.
        float scale = 1;
        glfwGetWindowContentScale(window, &scale, nullptr);
        const auto fits = [scale](GLFWmonitor* monitor) {
            float its = 1;
            glfwGetMonitorContentScale(monitor, &its, nullptr);
            return its == scale;
        };
        if (best == nullptr || !fits(best)) {
            GLFWmonitor** found = std::find_if(monitors, monitors + count, fits);
            best = found != monitors + count ? *found : best;
        }
        return best;
    }
    // Elsewhere: the monitor that shows most of the window.
    int most = 0;
    for (int i = 0; i < count; ++i) {
        const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
        int x = 0;
        int y = 0;
        glfwGetMonitorPos(monitors[i], &x, &y);
        const int wide = std::min(before.x + before.width, x + mode->width) - std::max(before.x, x);
        const int high = std::min(before.y + before.height, y + mode->height) - std::max(before.y, y);
        if (wide > 0 && high > 0 && wide * high > most) {
            most = wide * high;
            best = monitors[i];
        }
    }
    return best;
}

}  // namespace

bool isFullScreen() { return glfwGetWindowMonitor(glfwGetCurrentContext()) != nullptr; }

void toggleFullScreen() {
    GLFWwindow* window = glfwGetCurrentContext();
    if (isFullScreen()) {
        // Never bigger than the screen it is leaving. Wayland closes the whole app if the window
        // is, for the moment before it has heard that full screen is over.
        int width = 0;
        int height = 0;
        glfwGetWindowSize(window, &width, &height);
        glfwSetWindowMonitor(window, nullptr, before.x, before.y, std::min(before.width, width),
                             std::min(before.height, height), GLFW_DONT_CARE);
        return;
    }
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
        glfwGetWindowPos(window, &before.x, &before.y);
    }
    glfwGetWindowSize(window, &before.width, &before.height);
    if (GLFWmonitor* monitor = monitorOf(window)) {
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }
}

}  // namespace ff

#endif
