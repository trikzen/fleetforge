#pragma once

#include <array>
#include <map>
#include <vector>

#include "render/renderer.hpp"

namespace ff {

// The colours only this renderer needs; what every look has is in Theme.
struct WarehouseLook {
    Color plank;       // the wood of a rack
    Color beam;        // orange, along both sides of a rack
    Color post;        // blue, at its corners
    std::array<Color, 4> cartons;
    Color tape;        // on the cartons
    Color zone;        // the floor where parcels are dropped off
    Color zoneMark;    // the line round it and the words on it
    Color door;        // loading doors
    Color window;
    Color paint;       // yellow floor lines and door posts
    Color body;        // a robot that is fine
    Color orderWaiting;
    Color orderTaken;
    float shadow;      // how dark shadows are, 0 to 1
    bool night;        // headlights and glowing lights
};

// What there is to see, apart from how. From a running simulation, or for a picture.
struct RobotView {
    const Agent* agent;
    Vector2 middle;  // on the screen
    float yaw;       // in degrees, 0 = looking down the map
};
struct WarehouseView {
    explicit WarehouseView(const Map& shown)
        : map(shown),
          orders(static_cast<std::size_t>(shown.width() * shown.height()), 0),
          popular(orders.size(), 0.0f) {}

    const Map& map;
    bool battery = false;        // off: no charging stations, just the wall they are set in
    // Per cell, row after row:
    std::vector<int> orders;     // 0 = none, 1 = a robot is coming, 2 = nobody has taken it yet
    std::vector<float> popular;  // popular shelves: share of the orders, 1 = as many as the top one
    std::vector<RobotView> robots;
};

// The warehouse of the 3D view seen straight from above: racks full of boxes, orange robots,
// loading doors and painted floors. By day, or in the night shift with the lights off.
class WarehouseRenderer : public Renderer {
public:
    WarehouseRenderer(const Theme& theme, const WarehouseLook& look);
    ~WarehouseRenderer() override;

    void draw(const Simulation& sim, float alpha, Rectangle area) const override;
    void drawPicture(const Map& map, GridPos picked, const std::vector<Agent>& agents,
                     Rectangle area) const override;

protected:
    void drawLegendIcon(LegendItem item, Vector2 middle, float r) const override;

private:
    void drawWarehouse(const WarehouseView& view, const MapLayout& at) const;
    void drawFloor(const WarehouseView& view, const MapLayout& at) const;
    void drawDropOffs(const Map& map, const MapLayout& at) const;
    void drawBoxMark(Vector2 middle, float size) const;
    void drawFloorLines(const Map& map, const MapLayout& at) const;
    void drawShadows(const WarehouseView& view, const MapLayout& at) const;
    void drawFloorLights(const WarehouseView& view, const MapLayout& at) const;
    void drawRack(const WarehouseView& view, GridPos cell, const MapLayout& at, int order) const;
    void drawWalls(const WarehouseView& view, const MapLayout& at) const;
    void drawRobotAt(Vector2 middle, float size, float yaw, const Agent& agent, bool low) const;
    void drawCarton(Rectangle box, Color colour, bool tapeAcross) const;
    void updateYaws(const Simulation& sim) const;

    const WarehouseLook& look_;
    Texture2D concrete_{};  // faint stains, so the floor isn't one flat colour
    Font paintFont_{};      // for the words on the floor
    // Which way each robot looks, by id, in degrees. The engine only knows cells, so turning is
    // made up here. mutable: draw() is const, but this only remembers how the last frame looked.
    mutable std::map<int, float> yaws_;
};

const WarehouseLook& warehouseLookFor(Shift shift);

}  // namespace ff
