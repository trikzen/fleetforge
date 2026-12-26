#pragma once

#include "raylib.h"
#include "render/3d/scene.hpp"

namespace ff::view3d {

enum class CameraMode { Free, Follow, RobotEye };

struct View {
    Vector3 eye{0, 10, 10};
    Vector3 target{};
    float fovDegrees = 40;
};

// What the mouse, fingers and keys asked of the camera this frame.
struct CameraInput {
    Vector2 turn{};   // pixels dragged to look around
    Vector2 slide{};  // pixels dragged to move over the floor
    float zoom = 0;   // wheel clicks, positive = closer
    Vector2 walk{};   // keys: -1 to 1, right and ahead
};

// Three cameras: free to move around the warehouse, behind a robot, and on a robot's nose.
// Switching glides from one to the other.
class CameraRig {
public:
    void setMode(CameraMode mode);
    CameraMode mode() const { return mode_; }

    // How big the map is, and the picture: its width divided by its height.
    void setMap(int columns, int rows, float aspect);
    void showWholeMap(bool glide);

    // map: to look over the racks. robot: the one to follow, or nullptr. pixelsHigh: the height of the picture.
    void update(const CameraInput& input, const Map& map, const RobotPose* robot, float seconds,
                float pixelsHigh);

    const View& view() const { return view_; }
    ViewHint hint(const RobotPose* robot) const;

private:
    CameraMode mode_ = CameraMode::Free;
    View view_;
    float blend_ = 1;  // 0 to 1 while gliding from from_ to the new camera
    View from_;
    float inside_ = 0;
    // Free camera: it circles a point on the floor.
    Vector3 centre_{};
    float yaw_ = 0.45f;
    float pitch_ = 0.75f;
    float distance_ = 30;
    float columns_ = 1;
    float rows_ = 1;
    float wholeMapDistance_ = 30;
    // Follow and robot's eye
    float robotYaw_ = 0;    // smoothed, so corners don't jerk
    bool robotYawKnown_ = false;
    float lookYaw_ = 0;     // looked around by dragging
    float lookPitch_ = 0;
    float followDistance_ = 3.4f;
    float followPitch_ = 0.62f;  // steeper where a rack is in the way
};

}  // namespace ff::view3d
