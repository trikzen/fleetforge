#pragma once

#include <optional>

#include "engine/config.hpp"
#include "engine/simulation.hpp"
#include "raylib.h"
#include "render/3d/brightness.hpp"
#include "render/3d/camera_rig.hpp"
#include "render/3d/quality.hpp"
#include "render/3d/renderer3d.hpp"
#include "render/3d/scene.hpp"
#include "render/renderer.hpp"

namespace ff::view3d {

// The 3D view of the simulation: the scene, the camera, and what the mouse does in it. This is the
// only part of render/3d/ that the app uses.
class View3D {
public:
    // Only while the window is open. Throws std::runtime_error if the graphics card can't do it.
    View3D();

    // Reads the mouse, fingers and arrow keys, which move the camera in the next draw(). `area` is
    // where the view is, in layout pixels; overView: the mouse is on it and on nothing else.
    // Returns the id of a robot that was clicked. A drag is not a click.
    std::optional<int> handleInput(const Simulation& sim, Rectangle area, bool overView);

    void setCamera(const Simulation& sim, CameraMode mode);
    void showWholeMap();  // the free camera glides back to where it started
    void followNext(const Simulation& sim);

    // Draws into `area`. Call it outside beginScaledDrawing(): it works in real pixels. alpha is as
    // for Renderer::draw(). measure: this frame's time says something about how fast 3D is, so the
    // automatic quality may follow from it. brightness: in percent, of this shift.
    void draw(const Simulation& sim, float alpha, Shift shift, int brightness, BatteryBars bars,
              QualityChoice quality, Rectangle area, bool measure);
    // What lies over the picture, in layout pixels: the battery of the robot under the mouse.
    void drawOver(const Simulation& sim, Rectangle area) const;

private:
    int robotUnder(const Simulation& sim, Rectangle area, Vector2 mouse) const;  // its id, or -1
    void chooseQuality(QualityChoice choice, Rectangle area, bool measure);
    void adaptQuality(Rectangle area, bool measure);

    Renderer3D renderer_;
    Scene scene_{renderer_.lengthOfWords()};
    CameraRig camera_;
    CameraInput input_;
    int robotId_ = -1;  // the one to follow
    int hoveredRobot_ = -1;

    // Dragging
    Vector2 mouseBefore_{};
    Vector2 pressedAt_{};
    bool pressed_ = false;  // the left button went down on the view, and is still down
    bool dragging_ = false;
    bool sliding_ = false;  // the same for the right or middle button
    float pinch_ = 0;       // distance between two fingers in the last frame, 0 = no pinch

    Quality quality_ = Quality::Medium;
    // For the automatic one: the best that still runs smoothly
    int tooSlow_ = 99;  // the lowest quality that didn't
    int skipFrames_ = 0;
    double measuredSeconds_ = 0;
    int measuredFrames_ = 0;
    float measuredSize_ = 0;  // of the view, when tooSlow_ was found
};

}  // namespace ff::view3d
