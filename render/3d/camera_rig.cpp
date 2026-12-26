#include "render/3d/camera_rig.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace ff::view3d {

namespace {

constexpr float kTurnPerPixel = 0.005f;
constexpr float kFreeFov = 40;

constexpr float kFollowPitch = 0.62f;

float ease(float t) { return t * t * (3 - 2 * t); }

// How steeply the camera must look down to see a robot over the racks behind it. ahead: which way it
// looks; reach: how far behind the robot it is.
float pitchOverRacks(const Map& map, Vector3 robot, Vector3 ahead, float reach) {
    for (float back = 0.5f; back < reach; back += 0.1f) {
        const int x = static_cast<int>(std::floor(robot.x - ahead.x * back + map.width() / 2.0f));
        const int y = static_cast<int>(std::floor(robot.z - ahead.z * back + map.height() / 2.0f));
        if (map.contains(x, y) && map.at(x, y) == Cell::Shelf) {
            // The first one is the hardest to look over.
            return std::max(kFollowPitch, std::atan2(Scene::kRackHeight - 0.4f, back));
        }
    }
    return kFollowPitch;
}

}  // namespace

void CameraRig::setMode(CameraMode mode) {
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    from_ = view_;
    blend_ = 0;
    robotYawKnown_ = false;
    lookYaw_ = 0;
    lookPitch_ = 0;
}

void CameraRig::setMap(int columns, int rows, float aspect) {
    columns_ = static_cast<float>(columns);
    rows_ = static_cast<float>(rows);
    // Far enough for the map's diagonal, which is what you see from a corner.
    const float across = std::hypot(columns_, rows_) * 0.9f;
    const float fit = std::tan(kFreeFov * DEG2RAD / 2) * 2;
    const float before = wholeMapDistance_;
    wholeMapDistance_ = std::max(across * 1.22f / (fit * aspect), across * 0.88f / fit) + 3;
    distance_ *= wholeMapDistance_ / before;  // with more room you see it bigger
}

void CameraRig::showWholeMap(bool glide) {
    centre_ = {0, 0, 0.6f};
    yaw_ = 0.45f;
    pitch_ = 0.78f;
    distance_ = wholeMapDistance_;
    from_ = view_;
    blend_ = glide ? 0.0f : 1.0f;
}

void CameraRig::update(const CameraInput& input, const Map& map, const RobotPose* robot,
                       float seconds, float pixelsHigh) {
    View wanted;
    if (mode_ == CameraMode::Free || robot == nullptr) {
        yaw_ -= input.turn.x * kTurnPerPixel;
        pitch_ = Clamp(pitch_ + input.turn.y * kTurnPerPixel, 0.12f, 1.55f);
        distance_ = Clamp(distance_ * std::pow(0.88f, input.zoom), 3,
                          std::max(60.0f, wholeMapDistance_ * 1.3f));
        const Vector3 ahead{-std::sin(yaw_), 0, -std::cos(yaw_)};
        const Vector3 right{-ahead.z, 0, ahead.x};
        // Sliding keeps the floor under the mouse: this is how big one pixel is over there.
        const float pixel = 2 * distance_ * std::tan(kFreeFov * DEG2RAD / 2) / pixelsHigh;
        const float speed = distance_ * 0.7f * seconds;
        const float moveRight = -input.slide.x * pixel + input.walk.x * speed;
        const float moveAhead =
            input.slide.y * pixel / std::max(0.35f, std::sin(pitch_)) + input.walk.y * speed;
        centre_ = Vector3Add(centre_, Vector3Add(Vector3Scale(right, moveRight),
                                                 Vector3Scale(ahead, moveAhead)));
        centre_.x = Clamp(centre_.x, -columns_ / 2, columns_ / 2);
        centre_.z = Clamp(centre_.z, -rows_ / 2, rows_ / 2);
        wanted.target = {centre_.x, 0.3f, centre_.z};
        wanted.eye = {centre_.x - ahead.x * distance_ * std::cos(pitch_),
                      0.3f + distance_ * std::sin(pitch_),
                      centre_.z - ahead.z * distance_ * std::cos(pitch_)};
        wanted.fovDegrees = kFreeFov;
    } else {
        if (!robotYawKnown_) {
            robotYaw_ = robot->yaw;
            robotYawKnown_ = true;
        }
        const float quickness = mode_ == CameraMode::RobotEye ? 7.0f : 3.5f;
        robotYaw_ += std::remainder(robot->yaw - robotYaw_, 2 * PI) *
                     (1 - std::exp(-seconds * quickness));
        lookYaw_ -= input.turn.x * kTurnPerPixel;
        followDistance_ = Clamp(followDistance_ * std::pow(0.88f, input.zoom), 1.6f, 12);

        const Vector3 at = robot->position;
        const float yaw = robotYaw_ + lookYaw_;
        const Vector3 ahead{std::sin(yaw), 0, std::cos(yaw)};
        if (mode_ == CameraMode::Follow) {
            lookPitch_ = Clamp(lookPitch_ + input.turn.y * kTurnPerPixel, -0.45f, 0.8f);
            const float steep =
                pitchOverRacks(map, at, ahead, followDistance_ * std::cos(kFollowPitch));
            followPitch_ += (steep - followPitch_) * (1 - std::exp(-seconds * 4));
            const float pitch = std::min(followPitch_ + lookPitch_, 1.5f);
            wanted.eye = {at.x - ahead.x * followDistance_ * std::cos(pitch),
                          0.7f + followDistance_ * std::sin(pitch),
                          at.z - ahead.z * followDistance_ * std::cos(pitch)};
            wanted.target = {at.x + ahead.x * 1.1f, 0.6f, at.z + ahead.z * 1.1f};
            wanted.fovDegrees = 55;
        } else {
            lookPitch_ = Clamp(lookPitch_ + input.turn.y * kTurnPerPixel, -0.6f, 0.6f);
            const Vector3 nose{std::sin(robotYaw_), 0, std::cos(robotYaw_)};
            wanted.eye = {at.x + nose.x * 0.3f, 0.62f, at.z + nose.z * 0.3f};
            wanted.target = {wanted.eye.x + ahead.x, wanted.eye.y + 0.06f - std::tan(lookPitch_),
                             wanted.eye.z + ahead.z};
            wanted.fovDegrees = 68;
        }
    }

    blend_ = std::min(1.0f, blend_ + seconds / 0.8f);
    const float t = ease(blend_);
    view_.eye = Vector3Lerp(from_.eye, wanted.eye, t);
    view_.target = Vector3Lerp(from_.target, wanted.target, t);
    view_.fovDegrees = Lerp(from_.fovDegrees, wanted.fovDegrees, t);

    // Inside when the camera is low enough to be under the ceiling, so there is never a moment
    // where the ceiling hides the view.
    const bool followsRobot = mode_ != CameraMode::Free && robot != nullptr;
    const float insideNow = followsRobot && view_.eye.y < 4.0f ? 1.0f : 0.0f;
    inside_ += (insideNow - inside_) * (1 - std::exp(-seconds * 6));
}

ViewHint CameraRig::hint(const RobotPose* robot) const {
    ViewHint hint;
    // Above the ceiling it must be gone at once.
    hint.inside = view_.eye.y < 4.2f ? inside_ : std::min(inside_, 0.49f);
    const Vector3 back = Vector3Subtract(view_.eye, view_.target);
    const Vector3 flat{back.x, 0, back.z};
    if (Vector3Length(flat) > 0.05f) {
        hint.fromSide = Vector3Scale(Vector3Normalize(flat),
                                     std::min(1.0f, Vector3Length(flat) / Vector3Length(back) * 2));
        hint.signYaw = std::atan2(flat.x, flat.z);
    }
    const bool onNose = mode_ == CameraMode::RobotEye && robot != nullptr && blend_ > 0.9f;
    hint.hiddenRobot = onNose ? robot->id : -1;
    return hint;
}

}  // namespace ff::view3d
