#include "render/3d/view3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "raymath.h"
#include "render/screen_scale.hpp"

namespace ff::view3d {

namespace {

constexpr float kDragStart = 6;  // layout pixels; less is a click with an unsteady hand
constexpr int kFramesToSkip = 30;  // after the first frame or another quality: those are slow

const Agent* findRobot(const Simulation& sim, int id) {
    for (const Agent& agent : sim.agents()) {
        if (agent.id == id) {
            return &agent;
        }
    }
    return nullptr;
}

bool isWorking(const Agent& agent) {
    return agent.state != AgentState::Idle && agent.state != AgentState::Broken;
}

bool isDown(int key) { return IsKeyDown(key); }

// A copy, and only for the renderer: the scene keeps the Look it was built with, so another
// brightness doesn't build it again.
Look brightened(Look look, Shift shift, int percent) {
    const float factor = brightnessFactor(shift, percent);
    if (shift == Shift::Night) {  // lamps and everything that glows keep their own light
        look.sun = Vector3Scale(look.sun, factor);
        look.sky = Vector3Scale(look.sky, factor);
        look.ground = Vector3Scale(look.ground, factor);
    } else {
        look.exposure *= factor;
    }
    return look;
}

}  // namespace

View3D::View3D() : skipFrames_(kFramesToSkip) {}

void View3D::setCamera(const Simulation& sim, CameraMode mode) {
    const bool startsFollowing =
        camera_.mode() == CameraMode::Free && mode != CameraMode::Free;
    if (startsFollowing) {
        const Agent* robot = findRobot(sim, robotId_);
        if (robot == nullptr || !isWorking(*robot)) {
            followNext(sim);  // start with one that is going somewhere
        }
    }
    camera_.setMode(mode);
}

void View3D::showWholeMap() { camera_.showWholeMap(true); }

// The next robot with something to do, or simply the next one if they are all idle.
void View3D::followNext(const Simulation& sim) {
    const std::vector<Agent>& robots = sim.agents();
    if (robots.empty()) {
        return;
    }
    std::size_t now = robots.size() - 1;  // if ours is gone, the next one is the first
    for (std::size_t i = 0; i < robots.size(); ++i) {
        now = robots[i].id == robotId_ ? i : now;
    }
    for (std::size_t i = 1; i <= robots.size(); ++i) {
        const Agent& candidate = robots[(now + i) % robots.size()];
        if (isWorking(candidate)) {
            robotId_ = candidate.id;
            return;
        }
    }
    robotId_ = robots[(now + 1) % robots.size()].id;
}

int View3D::robotUnder(const Simulation& sim, Rectangle area, Vector2 mouse) const {
    const Ray ray = renderer_.rayThrough(
        {(mouse.x - area.x) / area.width, (mouse.y - area.y) / area.height});
    const int inCamera = camera_.hint(scene_.robot(robotId_)).hiddenRobot;
    int nearest = -1;
    float distance = 1e9f;
    for (const RobotPose& pose : scene_.robots()) {
        const RayCollision hit =
            GetRayCollisionSphere(ray, {pose.position.x, 0.4f, pose.position.z}, 0.6f);
        if (pose.id != inCamera && hit.hit && hit.distance < distance) {
            distance = hit.distance;
            nearest = pose.id;
        }
    }
    if (nearest == -1) {
        return -1;
    }
    // Not one that stands behind a rack.
    const Map& map = sim.map();
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) == Cell::Shelf) {
                const Vector3 at = scene_.worldOf(static_cast<float>(x), static_cast<float>(y));
                const RayCollision rack = GetRayCollisionBox(
                    ray, {{at.x - 0.4f, 0, at.z - 0.4f}, {at.x + 0.4f, Scene::kRackHeight, at.z + 0.4f}});
                if (rack.hit && rack.distance < distance) {
                    return -1;
                }
            }
        }
    }
    return nearest;
}

std::optional<int> View3D::handleInput(const Simulation& sim, Rectangle area, bool overView) {
    input_ = {};
    input_.walk.x = static_cast<float>(isDown(KEY_RIGHT)) - static_cast<float>(isDown(KEY_LEFT));
    input_.walk.y = static_cast<float>(isDown(KEY_UP)) - static_cast<float>(isDown(KEY_DOWN));

    const Vector2 mouse = mousePosition();
    const Vector2 moved = Vector2Subtract(mouse, mouseBefore_);
    mouseBefore_ = mouse;
    hoveredRobot_ = overView ? robotUnder(sim, area, mouse) : -1;
    if (mouseHidden()) {  // something lies over the page
        pressed_ = false;
        sliding_ = false;
        return std::nullopt;
    }

    if (GetTouchPointCount() >= 2) {  // two fingers: pinch to zoom, move together to slide
        const float distance = std::max(1.0f, Vector2Distance(GetTouchPosition(0), GetTouchPosition(1)));
        if (pinch_ > 0) {
            input_.zoom = std::log(distance / pinch_) / -std::log(0.88f);
            input_.slide = moved;
        }
        pinch_ = overView || pinch_ > 0 ? distance : 0;
        pressed_ = false;  // the finger that stays down must not turn or click
        return std::nullopt;
    }
    pinch_ = 0;

    if (overView) {
        input_.zoom = GetMouseWheelMove();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            pressed_ = true;
            dragging_ = false;
            pressedAt_ = mouse;
            return std::nullopt;  // a finger just landed: the jump to it isn't a drag
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) {
            sliding_ = true;
        }
    }
    sliding_ = sliding_ && (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE));
    if (sliding_) {
        input_.slide = moved;
    }
    if (pressed_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        dragging_ = dragging_ || Vector2Distance(mouse, pressedAt_) > kDragStart;
        if (dragging_) {
            (isDown(KEY_LEFT_SHIFT) || isDown(KEY_RIGHT_SHIFT) ? input_.slide : input_.turn) = moved;
        }
    } else if (pressed_) {  // let go
        pressed_ = false;
        if (!dragging_ && hoveredRobot_ != -1) {
            return hoveredRobot_;
        }
    }
    return std::nullopt;
}

void View3D::draw(const Simulation& sim, float alpha, Shift shift, int brightness, BatteryBars bars,
                  QualityChoice quality, Rectangle area, bool measure) {
    if (area.width < 1 || area.height < 1) {
        return;
    }
    const float seconds = std::min(GetFrameTime(), 0.1f);
    if (camera_.mode() != CameraMode::Free && findRobot(sim, robotId_) == nullptr) {
        followNext(sim);  // the one we followed was removed
    }
    const Look& look = lookOf(shift);
    const bool newMap = scene_.update(sim, look, alpha, seconds, {bars, hoveredRobot_},
                                      camera_.hint(scene_.robot(robotId_)));
    camera_.setMap(scene_.columns(), scene_.rows(), area.width / area.height);
    if (newMap) {
        camera_.showWholeMap(false);
    }
    camera_.update(input_, sim.map(), scene_.robot(robotId_), seconds, area.height);
    chooseQuality(quality, area, measure);
    renderer_.setQuality(quality_);

    const Rectangle pixels = realPixels(area);
    renderer_.draw(scene_, brightened(look, shift, brightness), camera_.view(), static_cast<int>(pixels.x),
                   GetRenderHeight() - static_cast<int>(pixels.y + pixels.height),
                   static_cast<int>(pixels.width), static_cast<int>(pixels.height));
}

void View3D::drawOver(const Simulation& sim, Rectangle area) const {
    const RobotPose* pose = scene_.robot(hoveredRobot_);
    const Agent* agent = findRobot(sim, hoveredRobot_);
    if (!sim.batteryOn() || pose == nullptr || agent == nullptr) {
        return;
    }
    const float above = agent->state == AgentState::Broken ? 0.8f : 0.2f;  // that sign is higher
    const std::optional<Vector2> at =
        renderer_.pointOf({pose->position.x, Scene::kSignHeight + above, pose->position.z});
    if (at) {
        beginClip(area);
        drawPercentage({area.x + at->x * area.width, area.y + at->y * area.height}, 0,
                       sim.batteryLevel(*agent));
        endClip();
    }
}

void View3D::chooseQuality(QualityChoice choice, Rectangle area, bool measure) {
    switch (choice) {
        case QualityChoice::Auto:   adaptQuality(area, measure); return;
        case QualityChoice::Low:    quality_ = Quality::Low; break;
        case QualityChoice::Medium: quality_ = Quality::Medium; break;
        case QualityChoice::High:   quality_ = Quality::High; break;
    }
    // Auto, when you go back to it, starts from here and measures everything again.
    tooSlow_ = 99;
    skipFrames_ = kFramesToSkip;
}

// Looks at the average of a second or so, then goes up or down one step.
void View3D::adaptQuality(Rectangle area, bool measure) {
    const float size = area.width * area.height;
    if (std::abs(size - measuredSize_) > measuredSize_ * 0.3f) {
        measuredSize_ = size;  // what was too slow for the old size may be fine now
        tooSlow_ = 99;
    }
    const double frame = GetFrameTime();
    if (!measure || frame > 1 || skipFrames_ > 0) {  // so long: the window or page was hidden
        skipFrames_ = std::max(0, skipFrames_ - 1);
        measuredSeconds_ = 0;
        measuredFrames_ = 0;
        return;
    }
    measuredSeconds_ += frame;
    ++measuredFrames_;
    if (measuredFrames_ < 60 && measuredSeconds_ < 2) {
        return;
    }
    const double average = measuredSeconds_ / measuredFrames_;
    const int level = static_cast<int>(quality_);
    if (average > 0.021 && quality_ != Quality::Lowest) {
        quality_ = static_cast<Quality>(level - 1);
        tooSlow_ = level;
        skipFrames_ = kFramesToSkip;
    } else if (average < 0.0175 && quality_ != Quality::High && level + 1 < tooSlow_) {
        quality_ = static_cast<Quality>(level + 1);
        skipFrames_ = kFramesToSkip;
    }
    measuredSeconds_ = 0;
    measuredFrames_ = 0;
}

}  // namespace ff::view3d
