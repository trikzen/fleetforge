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
void finishFullScreen() {}
void removeWindowShadow() {}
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

// Under Wayland a maximized window must keep its size, title bar included, or the app is closed.
// So full screen goes through the small window, and each step waits for the one before it.
enum class Next { Nothing, FullScreen, Maximize };
Next next = Next::Nothing;
bool maximizeAfter = false;  // it was maximized before full screen
int framesLeft = 0;          // then it gives up, so the button can't get stuck
constexpr int kFramesToWait = 120;

bool onWayland() { return glfwGetPlatform() == GLFW_PLATFORM_WAYLAND; }

void enterFullScreen(GLFWwindow* window) {
    if (onWayland()) {
        // The title bar and the shadow are little pictures that the app itself puts around its
        // window. In full screen they are only made empty, and WSL then leaves them on the
        // screen. Without decorations they are really removed.
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    } else {
        glfwGetWindowPos(window, &before.x, &before.y);
    }
    glfwGetWindowSize(window, &before.width, &before.height);
    if (GLFWmonitor* monitor = monitorOf(window)) {
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }
}

}  // namespace

bool isFullScreen() { return glfwGetWindowMonitor(glfwGetCurrentContext()) != nullptr; }

void toggleFullScreen() {
    if (next != Next::Nothing) {
        return;  // still busy with the last one
    }
    GLFWwindow* window = glfwGetCurrentContext();
    framesLeft = kFramesToWait;
    if (isFullScreen()) {
        // Never bigger than the screen it is leaving. Wayland closes the whole app if the window
        // is, for the moment before it has heard that full screen is over.
        int width = 0;
        int height = 0;
        glfwGetWindowSize(window, &width, &height);
        glfwSetWindowMonitor(window, nullptr, before.x, before.y, std::min(before.width, width),
                             std::min(before.height, height), GLFW_DONT_CARE);
        if (onWayland()) {
            glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
        }
        next = maximizeAfter ? Next::Maximize : Next::Nothing;
        maximizeAfter = false;
    } else if (onWayland() && glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE) {
        glfwRestoreWindow(window);
        next = Next::FullScreen;
    } else {
        enterFullScreen(window);
    }
}

void finishFullScreen() {
    if (next == Next::Nothing) {
        return;
    }
    GLFWwindow* window = glfwGetCurrentContext();
    --framesLeft;
    if (next == Next::Maximize) {
        // Nothing tells when full screen is really over, and asked too early it is forgotten.
        if (framesLeft > kFramesToWait - 15) {
            return;
        }
        glfwMaximizeWindow(window);
    } else if (glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_FALSE) {
        maximizeAfter = true;
        enterFullScreen(window);
    } else if (framesLeft > 0) {
        return;  // it is still maximized
    }
    next = Next::Nothing;
}

void removeWindowShadow() {
    // The square button in the title bar only hides the shadow, and WSL then leaves it on top of
    // the big window. libdecor, which draws it, forgets the shadow's picture when the decorations
    // go away. So off and on again gives the same title bar, with a shadow that shows nothing.
    if (onWayland()) {
        GLFWwindow* window = glfwGetCurrentContext();
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
    }
}

}  // namespace ff

#endif
