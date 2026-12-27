#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "engine/simulation.hpp"
#include "render/3d/gpu.hpp"
#include "render/3d/look.hpp"
#include "render/renderer.hpp"

namespace ff::view3d {

// The shapes to draw, one list per kind of shape.
struct ShapeLists {
    std::vector<Instance> boxes;
    std::vector<Instance> cylinders;
    std::vector<Instance> spheres;
    std::vector<Instance> cones;
    std::vector<Instance> bolts;
    void clear();
};

struct Lamp {  // a robot's headlights
    Vector3 position;
    Vector3 direction;
};
struct Glow {  // coloured light on the floor
    float x;
    float z;
    float radius;
    Color colour;
    float power;
};

// Where a robot is drawn. The engine only knows cells; turning is made up here.
struct RobotPose {
    int id = 0;
    Vector3 position{};
    float yaw = 0;  // 0 = facing down the map (+z)
};

// What the camera needs from the scene: seen from above or from inside, and from which side.
struct ViewHint {
    float inside = 0;    // 0 = looking in from outside, 1 = standing in the warehouse
    Vector3 fromSide{};  // points from what we look at towards the camera, flat
    float signYaw = 0;   // turns floating signs towards the camera
    int hiddenRobot = -1;  // robot's eye view: don't draw the robot we sit in
};

// Which robots show their battery.
struct BatterySigns {
    BatteryBars bars = BatteryBars::LowOrCharging;
    int hoveredRobot = -1;  // the one under the mouse always does
};

// Turns the simulation into shapes. It only reads the simulation.
class Scene {
public:
    static constexpr float kRackHeight = 2.0f;
    static constexpr float kSignHeight = 1.1f;  // of what floats above a robot

    // lengthOfWords: of those on the floor, when they are 1 high.
    explicit Scene(float lengthOfWords) : lengthOfWords_(lengthOfWords) {}

    // Once per frame. It sees by itself what changed: another map, the other shift, new orders.
    // alpha: how far through the current tick we are, 0 to 1. Returns true if the map is a new one.
    bool update(const Simulation& sim, const Look& look, float alpha, float seconds,
                const BatterySigns& batteries, const ViewHint& view);

    // Things that never move, boxes on the shelves, and everything else.
    ShapeLists fixed;
    ShapeLists stock;
    ShapeLists moving;
    ShapeLists walls;  // these cast no shadow, because they rise and sink with the camera
    bool fixedChanged = true;
    bool stockChanged = true;
    std::vector<Lamp> lamps;
    std::vector<Glow> glows;

    const std::vector<RobotPose>& robots() const { return poses_; }
    const RobotPose* robot(int id) const;

    // Cells to 3D: one cell is 1 x 1, and the middle of the map is at (0, 0).
    Vector3 worldOf(float column, float row, float height = 0) const;
    int columns() const { return columns_; }
    int rows() const { return rows_; }

private:
    void buildFixed(const Look& look);
    void buildFloorPaint(const Look& look);
    void buildRack(GridPos cell, const Look& look);
    void buildCharger(GridPos cell, const Look& look);
    void addChargerLights(GridPos cell, bool inUse, const Look& look);
    void buildStock(const Look& look);
    void buildWalls(const Look& look, float seconds, const ViewHint& view);
    bool isWall(int x, int y) const;
    void addRobot(const Simulation& sim, const Agent& agent, const RobotPose& pose,
                  const Look& look, const BatterySigns& batteries, const ViewHint& view);
    std::vector<int> shelfStates(const Simulation& sim) const;
    std::vector<float> popularShelves(const Simulation& sim) const;

    float lengthOfWords_;
    Map map_{1, 1};  // what the shapes were made for
    const Look* look_ = nullptr;
    int columns_ = 0;
    int rows_ = 0;
    bool battery_ = false;
    float time_ = 0;
    std::vector<int> shelfStates_;  // per cell: 0 = nothing, 1 = robot coming, 2 = waiting
    std::vector<float> popular_;    // per cell: share of the orders, 1 = as many as the top one
    std::vector<RobotPose> poses_;
    std::map<int, float> yaws_;  // by robot id, kept between frames to turn smoothly
    float wallHeights_[4] = {0, 0, 0, 0};  // north, south, west, east
};

}  // namespace ff::view3d
