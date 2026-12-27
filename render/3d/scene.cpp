#include "render/3d/scene.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "raymath.h"
#include "render/charger_facing.hpp"
#include "render/floor_paint.hpp"
#include "render/status_colours.hpp"

namespace ff::view3d {

namespace {

constexpr int kLevels = 3;          // shelves on top of each other in a rack
constexpr float kLevelHeight = 0.62f;
constexpr float kPinHeight = 2.55f;
constexpr float kLowWall = 0.3f;
constexpr float kHighWall = 3.4f;
constexpr float kCeiling = 4.5f;

constexpr Color kDark = {42, 45, 51, 255};
constexpr Color kBlack = {23, 24, 27, 255};
constexpr Color kWhite = {226, 230, 235, 255};
constexpr Color kInk = {24, 27, 33, 255};
constexpr Color kMetal = {141, 147, 156, 255};
constexpr Color kRed = {229, 38, 43, 255};
constexpr Color kGreen = {61, 255, 122, 255};
constexpr Color kCyan = {89, 200, 255, 255};
constexpr Color kYellow = {255, 210, 31, 255};
constexpr Color kWarmWhite = {255, 233, 176, 255};
constexpr Color kBrokenGrey = {125, 128, 134, 255};
constexpr Color kHeadlight = {255, 244, 216, 255};
constexpr Color kDockLight = {255, 194, 122, 255};
constexpr Color kChargerFree = {64, 156, 255, 255};
constexpr Color kContact = {214, 132, 72, 255};
constexpr Color kBolt = {255, 205, 24, 255};

constexpr float kTowerFront = -0.48f;  // just behind the nose of a robot that stands on the charger
constexpr float kNicheDepth = 0.8f;    // the room for the tower behind a charger in an outer wall

// Turned around the upright axis, then moved.
Instance place(Vector3 at, float yaw, Vector3 size, Color colour, float roughness, float glow,
               Material material, float roundness) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return {{c, 0, s, at.x},
            {0, 1, 0, at.y},
            {-s, 0, c, at.z},
            {size.x, size.y, size.z, std::min({roundness, size.x * 0.48f, size.y * 0.48f,
                                               size.z * 0.48f})},
            {colour.r / 255.0f, colour.g / 255.0f, colour.b / 255.0f, glow},
            {static_cast<float>(material), roughness, 0, 0}};
}

struct Paint {
    float roughness = 0.6f;
    float glow = 0;
    Material material = Material::Plain;
    float roundness = 0.015f;
};

void box(ShapeLists& to, Vector3 at, Vector3 size, Color colour, Paint paint = {}, float yaw = 0) {
    to.boxes.push_back(place(at, yaw, size, colour, paint.roughness, paint.glow, paint.material,
                             paint.roundness));
}
void cylinder(ShapeLists& to, Vector3 at, float radius, float height, Color colour,
              Paint paint = {}) {
    to.cylinders.push_back(place(at, 0, {radius * 2, height, radius * 2}, colour, paint.roughness,
                                 paint.glow, paint.material, 0));
}
void sphere(ShapeLists& to, Vector3 at, float radius, Color colour, Paint paint = {}) {
    const float d = radius * 2;
    to.spheres.push_back(
        place(at, 0, {d, d, d}, colour, paint.roughness, paint.glow, paint.material, 0));
}

// Paint on the floor: a thin box, this high. Robots drive over it.
constexpr float kPaintTop = 0.012f;
constexpr float kMarkTop = 0.018f;  // paint on top of paint

// The same random-looking number every time for the same cell, so boxes don't jump around.
float hashOf(int x, int y, int salt) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(salt) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) % 10000u) / 10000.0f;
}

Cell cellAt(const Map& map, int x, int y) {
    return map.contains(x, y) ? map.at(x, y) : Cell::Wall;
}

// A shelf in a rack that runs across the map instead of up and down.
bool runsAcross(const Map& map, int x, int y) {
    const auto shelf = [&](int cx, int cy) { return cellAt(map, cx, cy) == Cell::Shelf; };
    const bool vertical = shelf(x, y - 1) || shelf(x, y + 1);
    return !vertical && (shelf(x - 1, y) || shelf(x + 1, y));
}

// A spot on the floor, turned: from its own right, up and ahead to the world.
struct Spot {
    Vector3 middle{};
    float yaw = 0;
    Vector3 at(float right, float up, float ahead) const {
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        return {middle.x + right * c + ahead * s, middle.y + up,
                middle.z - right * s + ahead * c};
    }
};

// Which way a charger faces, as a yaw. No value: no room for a tower.
std::optional<float> chargerYaw(const Map& map, GridPos cell) {
    const std::optional<GridPos> ahead = chargerFacing(map, cell);
    if (!ahead) {
        return std::nullopt;
    }
    return std::atan2(static_cast<float>(ahead->x), static_cast<float>(ahead->y));
}

float turnTowards(float from, float to, float share) {
    const float difference = std::remainder(to - from, 2 * PI);  // the short way round
    return from + difference * share;
}

}  // namespace

void ShapeLists::clear() {
    boxes.clear();
    cylinders.clear();
    spheres.clear();
    cones.clear();
    bolts.clear();
}

Vector3 Scene::worldOf(float column, float row, float height) const {
    return {column - (columns_ - 1) / 2.0f, height, row - (rows_ - 1) / 2.0f};
}

const RobotPose* Scene::robot(int id) const {
    for (const RobotPose& pose : poses_) {
        if (pose.id == id) {
            return &pose;
        }
    }
    return nullptr;
}

// With batteries off, a charging station is just the wall it is set in.
bool Scene::isWall(int x, int y) const {
    const Cell cell = cellAt(map_, x, y);
    return cell == Cell::Wall || (cell == Cell::Charger && !battery_);
}

// One cell of rack: shelves with beams in front, and posts every second cell.
void Scene::buildRack(GridPos cell, const Look& look) {
    const Vector3 at = worldOf(static_cast<float>(cell.x), static_cast<float>(cell.y));
    const bool across = runsAcross(map_, cell.x, cell.y);
    const auto isShelf = [&](int step) {
        return cellAt(map_, across ? cell.x + step : cell.x, across ? cell.y : cell.y + step) ==
               Cell::Shelf;
    };
    int fromStart = 0;
    while (isShelf(-1 - fromStart)) {
        ++fromStart;
    }
    // (along the rack, across it) to 3D
    const auto spot = [&](float along, float aside, float height) {
        return across ? Vector3{at.x + along, height, at.z + aside}
                      : Vector3{at.x + aside, height, at.z + along};
    };
    const auto sized = [&](float along, float aside, float height) {
        return across ? Vector3{along, height, aside} : Vector3{aside, height, along};
    };
    const float top = kLevels * kLevelHeight + 0.12f;
    for (const float aside : {-0.44f, 0.44f}) {
        if (fromStart % 2 == 0) {
            box(fixed, spot(-0.46f, aside, top / 2), sized(0.07f, 0.07f, top), look.rackPost,
                {.roughness = 0.45f});
        }
        if (!isShelf(1)) {
            box(fixed, spot(0.46f, aside, top / 2), sized(0.07f, 0.07f, top), look.rackPost,
                {.roughness = 0.45f});
        }
    }
    for (int level = 0; level < kLevels; ++level) {
        const float height = 0.1f + level * kLevelHeight;
        box(fixed, spot(0, 0, height), sized(1, 0.92f, 0.045f), look.rackShelf,
            {.roughness = 0.7f, .roundness = 0});
        for (const float aside : {-0.455f, 0.455f}) {
            box(fixed, spot(0, aside, height - 0.01f), sized(1, 0.05f, 0.1f), look.rackBeam,
                {.roughness = 0.45f, .roundness = 0});
        }
    }
}

// The same paint as in 2D: lines round the shelves, drop-off areas and no access zones.
void Scene::buildFloorPaint(const Look& look) {
    const auto paint = [&](const PaintBox& where, float top, Color colour,
                           Material material = Material::Paint) {
        // Paint on paint is a hair wider, or their sides would flicker through each other.
        const float wider = top > kPaintTop ? 0.004f : 0.0f;
        box(fixed,
            {where.x + where.width / 2 - columns_ / 2.0f, top / 2,
             where.y + where.height / 2 - rows_ / 2.0f},
            {where.width + wider, top, where.height + wider}, colour,
            {.roughness = 0.6f, .material = material, .roundness = 0});
    };
    const auto wholeCell = [](GridPos p) {
        return PaintBox{static_cast<float>(p.x), static_cast<float>(p.y), 1, 1};
    };

    for (const PaintBox& line : shelfLines(map_, 0.28f, 0.07f)) {
        paint(line, kPaintTop, look.paint);
    }

    constexpr float kEdge = 0.09f;
    for (const DropOffArea& area : dropOffAreas(map_, lengthOfWords_, 0)) {
        for (const GridPos& p : area.cells) {
            paint(wholeCell(p), kPaintTop, look.zone);
            for (const PaintBox& line : zoneBorder(map_, p, kEdge)) {
                paint(line, kMarkTop, look.zoneMark);
            }
            if (area.words.empty()) {  // too small for words: a painted box, with tape on it
                const float left = static_cast<float>(p.x) + 0.27f;
                const float top = static_cast<float>(p.y) + 0.27f;
                constexpr float kSize = 0.46f;
                constexpr float kLine = 0.07f;
                paint({left, top, kSize, kLine}, kMarkTop, look.zoneMark);
                paint({left, top + kSize - kLine, kSize, kLine}, kMarkTop, look.zoneMark);
                paint({left, top, kLine, kSize}, kMarkTop, look.zoneMark);
                paint({left + kSize - kLine, top, kLine, kSize}, kMarkTop, look.zoneMark);
                paint({left + (kSize - kLine) / 2, top, kLine, kSize / 2}, kMarkTop, look.zoneMark);
            }
        }
        for (const PaintedWords& words : area.words) {
            // One thin box as big as the words. The shader paints the letters on it.
            const Vector3 size{words.size * lengthOfWords_, kMarkTop, words.size};
            Instance label = place({words.x - columns_ / 2.0f, kMarkTop / 2, words.y - rows_ / 2.0f},
                                   words.down ? -PI / 2 : 0.0f, size, look.zone, 0.6f, 0,
                                   Material::Words, 0);
            label.surface[2] = size.x;
            label.surface[3] = size.z;
            fixed.boxes.push_back(label);
        }
    }

    for (int y = 0; y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            if (map_.at(x, y) == Cell::NoAccess) {
                paint(wholeCell({x, y}), kPaintTop, kNoAccessStripe, Material::NoAccess);
                for (const PaintBox& line : zoneBorder(map_, {x, y}, kEdge)) {
                    paint(line, kMarkTop, kNoAccessStripe);
                }
            }
        }
    }
}

// The floor with its paint, racks and chargers.
void Scene::buildFixed(const Look& look) {
    fixed.clear();
    fixedChanged = true;

    const float width = static_cast<float>(columns_);
    const float depth = static_cast<float>(rows_);
    box(fixed, {0, -0.05f, 0}, {width, 0.1f, depth}, look.floor,
        {.roughness = 0.5f, .material = Material::Concrete, .roundness = 0});
    // The ground outside.
    box(fixed, {0, -0.16f, 0}, {width + 160, 0.1f, depth + 160},
        look.headlights ? Color{42, 45, 53, 255} : Color{155, 154, 149, 255},
        {.roughness = 0.9f, .roundness = 0});
    buildFloorPaint(look);

    for (int y = 0; y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            const Cell cell = map_.at(x, y);
            if (cell == Cell::Shelf) {
                buildRack({x, y}, look);
            } else if (cell == Cell::Charger && battery_) {
                buildCharger({x, y}, look);
            }
        }
    }
}

// A charging tower with a pad in front of it. What changes colour is in addChargerLights.
void Scene::buildCharger(GridPos cell, const Look& look) {
    const std::optional<float> yaw = chargerYaw(map_, cell);
    const Spot spot{worldOf(static_cast<float>(cell.x), static_cast<float>(cell.y)),
                    yaw.value_or(0.0f)};
    const auto part = [&](Vector3 where, Vector3 size, Color colour, Paint paint) {
        box(fixed, where, size, colour, paint, spot.yaw);
    };
    const float boltGlow = look.headlights ? 1.8f : 2.0f;
    const auto bolt = [&](Vector3 where, Vector3 size) {
        fixed.bolts.push_back(
            place(where, spot.yaw, size, kBolt, 0.6f, boltGlow, Material::Plain, 0));
    };

    // The pad: rails left and right, strips that charge the robot, and a small bolt.
    part(spot.at(0, 0.02f, 0), {0.96f, 0.05f, 0.96f}, kDark,
         {.roughness = 0.5f, .roundness = 0.02f});
    for (const float side : {-1.0f, 1.0f}) {
        part(spot.at(side * 0.445f, 0.07f, 0), {0.07f, 0.1f, 0.94f}, kWhite,
             {.roughness = 0.35f, .roundness = 0.03f});
        part(spot.at(side * 0.17f, 0.05f, -0.1f), {0.07f, 0.02f, 0.5f}, kContact,
             {.roughness = 0.3f, .roundness = 0.008f});
    }
    Instance flat = place(spot.at(0, 0.055f, 0.2f), spot.yaw, {0.2f, 0.3f, 0.03f}, kBolt, 0.6f,
                          boltGlow, Material::Plain, 0);
    // Lying on its back, with the top towards the tower: its up is back, and its front is up.
    const float c = std::cos(spot.yaw);
    const float s = std::sin(spot.yaw);
    const float turn[3][3] = {{c, -s, 0}, {0, 0, 1}, {-s, -c, 0}};
    for (int i = 0; i < 3; ++i) {
        flat.row0[i] = turn[0][i];
        flat.row1[i] = turn[1][i];
        flat.row2[i] = turn[2][i];
    }
    fixed.bolts.push_back(flat);
    if (!yaw) {
        return;
    }

    // The tower, with a bolt on a screen and the plug for the robot. There is a bolt on the back
    // too, for when you look over a wall that has sunk.
    constexpr float kThick = 0.32f;
    part(spot.at(0, 0.68f, kTowerFront - kThick / 2), {0.8f, 1.36f, kThick}, kWhite,
         {.roughness = 0.35f, .roundness = 0.07f});
    part(spot.at(0, 0.86f, kTowerFront), {0.62f, 0.8f, 0.03f}, kInk,
         {.roughness = 0.2f, .roundness = 0.012f});
    bolt(spot.at(0, 0.9f, kTowerFront + 0.025f), {0.42f, 0.62f, 0.06f});
    bolt(spot.at(0, 0.9f, kTowerFront - kThick), {0.42f, 0.62f, 0.06f});
    part(spot.at(0, 0.24f, kTowerFront), {0.34f, 0.12f, 0.05f}, kDark,
         {.roughness = 0.5f, .roundness = 0.02f});
    for (const float side : {-0.09f, 0.09f}) {
        part(spot.at(side, 0.24f, kTowerFront + 0.025f), {0.09f, 0.04f, 0.03f}, kContact,
             {.roughness = 0.3f, .roundness = 0.008f});
    }
}

// Blue: free. Green: a robot is charging.
void Scene::addChargerLights(GridPos cell, bool inUse, const Look& look) {
    const std::optional<float> yaw = chargerYaw(map_, cell);
    const Spot spot{worldOf(static_cast<float>(cell.x), static_cast<float>(cell.y)),
                    yaw.value_or(0.0f)};
    const Color colour = inUse ? kGreen : kChargerFree;
    const Paint light{.glow = look.headlights ? 2.2f : 1.6f, .roundness = 0.006f};
    for (const float side : {-0.445f, 0.445f}) {
        box(moving, spot.at(side, 0.125f, 0), {0.025f, 0.015f, 0.86f}, colour, light, spot.yaw);
    }
    if (yaw) {
        box(moving, spot.at(0, 0.38f, kTowerFront + 0.005f), {0.62f, 0.05f, 0.03f}, colour, light,
            spot.yaw);
    }
    if (look.headlights) {
        glows.push_back({spot.middle.x, spot.middle.z, 1.8f, colour, 0.6f});
    }
}

// Popular shelves have darker boxes, by the same rule as in 2D.
std::vector<float> Scene::popularShelves(const Simulation& sim) const {
    std::vector<float> popular(static_cast<std::size_t>(columns_ * rows_), 0.0f);
    for (int y = 0; sim.popularShelvesOn() && y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            const int rank = sim.popularityRank({x, y});
            if (rank > 0) {  // 0: not a shelf, or one that gets no orders
                popular[static_cast<std::size_t>(y * columns_ + x)] =
                    static_cast<float>(1 / std::pow(static_cast<double>(rank), sim.shelfSkew()));
            }
        }
    }
    return popular;
}

std::vector<int> Scene::shelfStates(const Simulation& sim) const {
    std::vector<int> states(static_cast<std::size_t>(columns_ * rows_), 0);
    for (const Order& order : sim.orders()) {
        if (order.status == OrderStatus::PickedUp) {
            continue;  // it has left the shelf
        }
        int& state = states[static_cast<std::size_t>(order.shelf.y * columns_ + order.shelf.x)];
        // A shelf can hold several orders. One nobody has taken yet is the one to show.
        state = std::max(state, order.status == OrderStatus::Waiting ? 2 : 1);
    }
    return states;
}

// The boxes on the shelves. Those of a shelf with an order get its colour.
void Scene::buildStock(const Look& look) {
    stock.clear();
    stockChanged = true;
    for (int y = 0; y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            if (map_.at(x, y) != Cell::Shelf) {
                continue;
            }
            const Vector3 at = worldOf(static_cast<float>(x), static_cast<float>(y));
            const bool across = runsAcross(map_, x, y);
            const int state = shelfStates_[static_cast<std::size_t>(y * columns_ + x)];
            const float darker = 0.6f * popular_[static_cast<std::size_t>(y * columns_ + x)];
            const Color orderColour = state == 2 ? look.orderWaiting : look.orderTaken;
            for (int level = 0; level < kLevels; ++level) {
                const float bottom = 0.1f + level * kLevelHeight + 0.0225f;
                const auto carton = [&](int which, float along, float w, float h, float d) {
                    const int salt = level * 10 + which;
                    const std::size_t shade =
                        static_cast<std::size_t>(hashOf(x, y, salt + 100) * 4) % 4;
                    const Vector3 middle =
                        across ? Vector3{at.x + along, bottom + h / 2, at.z}
                               : Vector3{at.x, bottom + h / 2, at.z + along};
                    const Vector3 size = across ? Vector3{d, h, w} : Vector3{w, h, d};
                    Paint paint{.roughness = 0.8f, .material = Material::Cardboard,
                                .roundness = 0.018f};
                    if (state != 0) {
                        paint.material = Material::Plain;
                        paint.glow = look.orderGlow;
                    }
                    const Color plain = ColorBrightness(look.cartons[shade], -darker);
                    box(stock, middle, size, state != 0 ? orderColour : plain, paint,
                        0.1f * (hashOf(x, y, salt + 200) - 0.5f));
                };
                const float kind = hashOf(x, y, level);
                if (kind < 0.18f && state == 0) {
                    carton(0, -0.2f, 0.6f, 0.3f, 0.4f);
                } else if (kind < 0.6f) {
                    carton(0, 0, 0.74f, 0.36f + 0.1f * hashOf(x, y, level + 50), 0.8f);
                } else {
                    carton(0, -0.23f, 0.7f, 0.44f, 0.4f);
                    carton(1, 0.23f, 0.66f, 0.32f, 0.4f);
                }
            }
        }
    }
}

// The outer walls sink on the side of the camera, so you can always look in. From inside they are
// all up, and there is a ceiling.
void Scene::buildWalls(const Look& look, float seconds, const ViewHint& view) {
    walls.clear();
    const Paint panels{.roughness = 0.8f, .material = Material::Panels, .roundness = 0.02f};
    const float inside = view.inside;
    const float full = kHighWall + (kCeiling - kHighWall) * inside;
    const Vector3 outward[4] = {{0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};

    for (int side = 0; side < 4; ++side) {
        const bool alongX = side < 2;
        const int length = alongX ? columns_ : rows_;
        const int edge = (side == 0 || side == 2) ? 0 : (alongX ? rows_ : columns_) - 1;
        const auto cellOn = [&](int i) { return alongX ? GridPos{i, edge} : GridPos{edge, i}; };

        const bool nearCamera = Vector3DotProduct(outward[side], view.fromSide) > 0.2f;
        const float wanted = nearCamera && inside < 0.5f ? kLowWall : full;
        wallHeights_[side] += (wanted - wallHeights_[side]) *
                              (1 - std::exp(-seconds * 9));
        const float height = wallHeights_[side];
        const float squash = wallHeights_[side] / full;

        const auto spot = [&](float i, float out, float y) {
            const Vector3 at = alongX ? worldOf(i, static_cast<float>(edge))
                                      : worldOf(static_cast<float>(edge), i);
            return Vector3{at.x + outward[side].x * out, y, at.z + outward[side].z * out};
        };
        const auto sized = [&](float along, float thick, float y) {
            return alongX ? Vector3{along, y, thick} : Vector3{thick, y, along};
        };

        for (int i = 0; i < length; ++i) {
            const GridPos cell = cellOn(i);
            if (isWall(cell.x, cell.y)) {
                // Join wall cells next to each other into one piece. The long sides own the corners.
                int end = i;
                while (end + 1 < length && isWall(cellOn(end + 1).x, cellOn(end + 1).y)) {
                    ++end;
                }
                float from = static_cast<float>(i);
                float to = static_cast<float>(end);
                if (!alongX) {
                    from = std::max(from, 1.0f);
                    to = std::min(to, static_cast<float>(length - 2));
                }
                if (to >= from) {
                    box(walls, spot((from + to) / 2, 0, height / 2),
                        sized(to - from + 1, 1, height), look.wall, panels);
                }
                i = end;
            } else if (map_.at(cell.x, cell.y) == Cell::Charger) {
                // A niche for the tower, open at the top so you can see it from above.
                const float along = static_cast<float>(i);
                box(walls, spot(along, 0.5f + kNicheDepth, height / 2), sized(1.1f, 0.1f, height),
                    look.wall, panels);
                box(walls, spot(along, 0.5f + kNicheDepth / 2, -0.05f),
                    sized(1, kNicheDepth, 0.1f), look.floor,
                    {.roughness = 0.5f, .material = Material::Concrete, .roundness = 0});
                for (const int step : {-1, 1}) {  // its sides, but not between two chargers
                    const GridPos next = cellOn(i + step);
                    if (isWall(next.x, next.y)) {
                        box(walls, spot(along + step * 0.525f, 0.5f + kNicheDepth / 2, height / 2),
                            sized(0.05f, kNicheDepth, height), look.wall, panels);
                    }
                }
            }
        }

        // Doors and windows only go where the wall is whole.
        const auto wholeWall = [&](float middle, float wide) {
            for (int i = static_cast<int>(std::floor(middle + 0.5f - wide / 2));
                 i < static_cast<int>(std::ceil(middle + 0.5f + wide / 2)); ++i) {
                const GridPos cell = cellOn(i);
                if (!map_.contains(cell.x, cell.y) || !isWall(cell.x, cell.y)) {
                    return false;
                }
            }
            return true;
        };
        // A charging tower against this wall would disappear behind a door.
        const auto chargerBefore = [&](float middle, float wide) {
            for (int i = static_cast<int>(std::floor(middle + 0.5f - wide / 2));
                 battery_ && i < static_cast<int>(std::ceil(middle + 0.5f + wide / 2)); ++i) {
                const GridPos cell = cellOn(i);
                if (cellAt(map_, cell.x - static_cast<int>(outward[side].x),
                           cell.y - static_cast<int>(outward[side].z)) == Cell::Charger) {
                    return true;
                }
            }
            return false;
        };
        if (side == 0) {  // loading doors
            const int doors = std::max(1, columns_ / 7);
            for (int i = 0; i < doors; ++i) {
                const float along = (i + 0.5f) * columns_ / doors - 0.5f;
                if (!wholeWall(along, 3) || chargerBefore(along, 3)) {
                    continue;
                }
                const float high = 2.5f * squash;
                box(walls, spot(along, -0.51f, high / 2), sized(3, 0.06f, high), look.door,
                    {.roughness = 0.5f, .roundness = 0});
                for (int k = 1; k < 5; ++k) {
                    box(walls, spot(along, -0.545f, high * k / 5), sized(2.96f, 0.03f, 0.03f),
                        {74, 80, 88, 255}, {.roundness = 0});
                }
                for (const float aside : {-1.57f, 1.57f}) {
                    box(walls, spot(along + aside, -0.52f, high * 0.52f),
                        sized(0.14f, 0.1f, high * 1.04f), look.paint);
                }
                if (look.headlights && squash > 0.5f) {
                    box(walls, spot(along, -0.58f, 2.85f * squash), sized(1.2f, 0.12f, 0.1f),
                        kDockLight, {.glow = 3.2f});
                    const Vector3 at = spot(along, -1.3f, 0);
                    glows.push_back({at.x, at.z, 3.6f, kDockLight, 0.75f});
                }
            }
        } else if (squash > 0.5f) {  // windows
            const int windows = std::max(1, length / 6);
            for (int i = 0; i < windows; ++i) {
                const float along = (i + 0.5f) * length / windows - 0.5f;
                if (wholeWall(along, 2.4f)) {
                    box(walls, spot(along, -0.49f, 2.45f * squash), sized(2.4f, 0.06f, 0.9f),
                        look.window, {.roughness = 0.2f, .glow = look.windowGlow, .roundness = 0});
                }
            }
        }
    }

    // Walls in the middle of the map.
    const float middleHeight = 0.7f + 1.9f * inside;
    for (int y = 1; y + 1 < rows_; ++y) {
        for (int x = 1; x + 1 < columns_; ++x) {
            if (!isWall(x, y)) {
                continue;
            }
            int end = x;
            while (end + 2 < columns_ && isWall(end + 1, y)) {
                ++end;
            }
            Vector3 at = worldOf((x + end) / 2.0f, static_cast<float>(y), middleHeight / 2);
            box(walls, at, {static_cast<float>(end - x + 1), middleHeight, 1}, look.wall,
                {.roughness = 0.8f, .material = Material::Panels, .roundness = 0});
            x = end;
        }
    }

    if (inside > 0.5f) {
        const float width = columns_ + 4.0f;
        const float depth = rows_ + 4.0f;
        box(walls, {0, kCeiling + 0.1f, 0}, {width, 0.2f, depth}, look.ceiling,
            {.roughness = 0.9f, .roundness = 0});
        for (float z = -rows_ / 2.0f + 2.5f; z < rows_ / 2.0f; z += 5) {
            box(walls, {0, kCeiling - 0.16f, z}, {width, 0.32f, 0.2f}, look.rackPost,
                {.roughness = 0.5f, .roundness = 0});
        }
        for (float x = -columns_ / 2.0f + 4; x < columns_ / 2.0f; x += 7) {
            for (float z = -rows_ / 2.0f + 5; z < rows_ / 2.0f; z += 5) {
                // In the night shift only every other lamp is on, turned low.
                const float glow = look.headlights ? 0.35f : 1.6f;
                box(walls, {x, kCeiling - 0.36f, z}, {0.25f, 0.07f, 2.2f}, {238, 243, 255, 255},
                    {.glow = glow, .roundness = 0.02f});
            }
        }
    }
}

void Scene::addRobot(const Simulation& sim, const Agent& agent, const RobotPose& pose,
                     const Look& look, const BatterySigns& batteries, const ViewHint& view) {
    const float c = std::cos(pose.yaw);
    const float s = std::sin(pose.yaw);
    // From the robot's own directions (right, up, ahead) to the world.
    const auto at = [&](float right, float up, float ahead) {
        return Vector3{pose.position.x + right * c + ahead * s, up,
                       pose.position.z - right * s + ahead * c};
    };
    const auto part = [&](Vector3 where, Vector3 size, Color colour, Paint paint) {
        box(moving, where, size, colour, paint, pose.yaw);
    };

    const bool broken = agent.state == AgentState::Broken;
    const bool blocked = !broken && agent.blocked;
    const bool charging = agent.state == AgentState::Charging;
    const bool low = sim.batteryOn() && sim.batteryLow(agent) && !charging;

    Color ring = kCyan;
    if (blocked || low) {
        ring = {255, 40, 40, 255};
    } else if (agent.isCarrying()) {
        ring = kWarmWhite;
    } else if (charging) {
        ring = kGreen;
    }

    if (pose.id != view.hiddenRobot) {
        part(at(0, 0.17f, 0), {0.70f, 0.12f, 0.80f}, kDark, {.roughness = 0.5f, .roundness = 0.04f});
        for (const float side : {-0.36f, 0.36f}) {
            // A wheel is a cylinder lying on its side.
            Instance wheel = place(at(side, 0.13f, 0), 0, {0.26f, 0.09f, 0.26f}, kBlack, 0.7f, 0,
                                   Material::Plain, 0);
            const float turn[3][3] = {{0, c, s}, {1, 0, 0}, {0, -s, c}};
            for (int i = 0; i < 3; ++i) {
                wheel.row0[i] = turn[0][i];
                wheel.row1[i] = turn[1][i];
                wheel.row2[i] = turn[2][i];
            }
            moving.cylinders.push_back(wheel);
            for (const float ahead : {-0.3f, 0.3f}) {
                sphere(moving, at(side * 0.55f, 0.06f, ahead), 0.06f, kBlack);
            }
        }
        const Color body = broken ? kBrokenGrey : (blocked ? kRed : look.robotBody);
        part(at(0, 0.31f, 0), {0.78f, 0.2f, 0.86f}, body, {.roughness = 0.32f, .roundness = 0.085f});
        part(at(0, 0.235f, 0), {0.795f, 0.03f, 0.875f}, broken ? kDark : ring,
             {.glow = broken ? 0.0f : look.statusGlow, .roundness = 0.014f});
        part(at(0, 0.32f, 0.425f), {0.44f, 0.085f, 0.03f}, kDark, {.roughness = 0.2f});
        for (const float side : {-0.14f, 0.14f}) {
            part(at(side, 0.32f, 0.438f), {0.09f, 0.05f, 0.02f}, broken ? kDark : kHeadlight,
                 {.glow = broken ? 0.0f : look.statusGlow * 1.3f, .roundness = 0.008f});
        }
        cylinder(moving, at(0, 0.42f, 0), 0.27f, 0.045f, kDark, {.roughness = 0.4f});
        cylinder(moving, at(0, 0.45f, 0), 0.235f, 0.02f, kMetal, {.roughness = 0.35f});
        if (agent.isCarrying()) {
            part(at(0, 0.71f, 0), {0.56f, 0.5f, 0.56f}, look.cargo,
                 {.roughness = 0.8f, .material = Material::Cardboard, .roundness = 0.02f});
            part(at(0.283f, 0.75f, 0.05f), {0.006f, 0.16f, 0.2f}, {246, 243, 236, 255},
                 {.roughness = 0.8f, .roundness = 0});
        }
    }

    // Signs that float above it and face the camera.
    if (pose.id != view.hiddenRobot) {
        const float signGlow = look.headlights ? 2.4f : 1.1f;
        const float top = agent.isCarrying() ? 1.25f : 0.9f;
        if (broken || blocked) {
            const Color colour = broken ? kYellow : Color{255, 42, 42, 255};
            box(moving, at(0, top + 0.5f, 0), {0.13f, 0.4f, 0.13f}, colour,
                {.glow = signGlow, .roundness = 0.05f}, view.signYaw);
            sphere(moving, at(0, top + 0.14f, 0), 0.085f, colour, {.glow = signGlow});
        } else if (showsBattery(sim, agent, batteries.bars) ||
                   (sim.batteryOn() && pose.id == batteries.hoveredRobot)) {
            const float level = static_cast<float>(sim.batteryLevel(agent));
            const Color colour = low ? Color{255, 48, 48, 255} : Color{53, 224, 106, 255};
            // A battery on its side: a white case with a tip, dark inside, filled from the left.
            const Spot sign{at(0, top + 0.1f, 0), view.signYaw};
            const auto piece = [&](float right, float ahead, Vector3 size, Color tint,
                                   Paint paint) {
                box(moving, sign.at(right, 0, ahead), size, tint, paint, sign.yaw);
            };
            constexpr float kFull = 0.63f;
            piece(0, 0, {0.74f, 0.32f, 0.06f}, kWhite, {.roughness = 0.5f, .roundness = 0.03f});
            piece(0.4f, 0, {0.07f, 0.15f, 0.05f}, kWhite, {.roughness = 0.5f, .roundness = 0.02f});
            piece(0, 0.02f, {0.67f, 0.25f, 0.04f}, kInk, {.roughness = 0.5f, .roundness = 0.015f});
            const float width = std::max(0.02f, kFull * level);
            piece((width - kFull) / 2, 0.038f, {width, 0.21f, 0.03f}, colour,
                  {.glow = look.headlights ? 2.2f : 1.6f, .roundness = 0.01f});
        }
    }

    if (look.headlights && !broken) {
        lamps.push_back({at(0, 0.42f, 0.5f),
                         Vector3Normalize({s, -0.16f, c})});
        glows.push_back({pose.position.x, pose.position.z, 1.5f, ring, 0.55f});
    }
}

bool Scene::update(const Simulation& sim, const Look& look, float alpha, float seconds,
                   const BatterySigns& batteries, const ViewHint& view) {
    time_ += seconds;
    const bool newMap = look_ == nullptr || map_ != sim.map();
    const bool newLook = look_ != &look;
    if (newMap) {
        map_ = sim.map();
        columns_ = map_.width();
        rows_ = map_.height();
        yaws_.clear();
    }
    look_ = &look;
    if (newMap || newLook || sim.batteryOn() != battery_) {
        battery_ = sim.batteryOn();
        buildFixed(look);
    }
    std::vector<int> states = shelfStates(sim);
    std::vector<float> popular = popularShelves(sim);
    if (newMap || newLook || states != shelfStates_ || popular != popular_) {
        shelfStates_ = std::move(states);
        popular_ = std::move(popular);
        buildStock(look);
    }

    moving.clear();
    lamps.clear();
    glows.clear();
    buildWalls(look, seconds, view);

    // Where the robots are now, turning smoothly towards where they drive.
    poses_.clear();
    for (const Agent& agent : sim.agents()) {
        const float dx = static_cast<float>(agent.current.x - agent.previous.x);
        const float dy = static_cast<float>(agent.current.y - agent.previous.y);
        RobotPose pose;
        pose.id = agent.id;
        pose.position = worldOf(agent.previous.x + dx * alpha, agent.previous.y + dy * alpha);
        float& yaw = yaws_[agent.id];
        if (const std::optional<float> wanted = headingOf(agent)) {
            // Minus: the screen's y points down, and here y points up.
            yaw = turnTowards(yaw, -*wanted * DEG2RAD, 1 - std::exp(-seconds * 14));
        }
        pose.yaw = yaw;
        poses_.push_back(pose);
    }

    std::size_t index = 0;
    for (const Agent& agent : sim.agents()) {
        addRobot(sim, agent, poses_[index++], look, batteries, view);
        if (agent.state == AgentState::Broken) {
            continue;
        }
        for (std::size_t i = agent.nextStep; i < agent.path.size(); ++i) {
            const GridPos p = agent.path[i];
            cylinder(moving, worldOf(static_cast<float>(p.x), static_cast<float>(p.y), 0.014f),
                     0.09f, 0.024f, look.route, {.glow = look.statusGlow});
        }
    }

    // A pin above every shelf with an order. Orders nobody has taken yet pulse.
    const float pulse = 0.5f + 0.5f * std::sin(time_ * 6);
    for (int y = 0; y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            const int state = shelfStates_[static_cast<std::size_t>(y * columns_ + x)];
            if (state == 0) {
                continue;
            }
            const bool waiting = state == 2;
            const Color colour = waiting ? look.orderWaiting : look.orderTaken;
            const float lift = waiting ? 0.08f * pulse : 0;
            const Vector3 at = worldOf(static_cast<float>(x), static_cast<float>(y));
            const Paint paint{.glow = look.headlights ? 2.4f : 1.15f};
            sphere(moving, {at.x, kPinHeight + 0.18f + lift, at.z}, 0.2f, colour, paint);
            moving.cones.push_back(place({at.x, kPinHeight - 0.1f + lift, at.z}, 0,
                                         {0.35f, 0.4f, 0.35f}, colour, 0.5f, paint.glow,
                                         Material::Plain, 0));
            if (look.headlights) {
                glows.push_back({at.x, at.z, 2.1f, colour, waiting ? 0.75f + 0.15f * pulse : 0.7f});
            }
        }
    }

    for (int y = 0; battery_ && y < rows_; ++y) {
        for (int x = 0; x < columns_; ++x) {
            if (map_.at(x, y) == Cell::Charger) {
                const GridPos cell{x, y};
                const auto& agents = sim.agents();
                const bool inUse = std::any_of(agents.begin(), agents.end(), [&](const Agent& a) {
                    return a.state == AgentState::Charging && a.current == cell;
                });
                addChargerLights(cell, inUse, look);
            }
        }
    }
    return newMap;
}

}  // namespace ff::view3d
