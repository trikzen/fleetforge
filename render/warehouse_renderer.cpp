#include "render/warehouse_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "render/screen_scale.hpp"
#include "render/status_colours.hpp"
#include "rlgl.h"

namespace ff {

namespace {

// The same colours as the 3D view (its look.cpp), lit: there the lamps make them lighter.
constexpr WarehouseLook kDay = {
    .plank = {176, 139, 94, 255},
    .beam = {232, 118, 43, 255},
    .post = {47, 93, 155, 255},
    .cartons = {{{205, 163, 112, 255}, {192, 148, 97, 255}, {217, 178, 130, 255},
                 {226, 217, 199, 255}}},
    .tape = {238, 220, 186, 255},
    .zone = {112, 178, 144, 255},
    .zoneMark = {250, 252, 252, 255},
    .door = {127, 139, 151, 255},
    .window = {168, 208, 236, 255},
    .paint = {236, 190, 40, 255},
    .body = {255, 138, 0, 255},
    .orderWaiting = {255, 84, 28, 255},
    .orderTaken = {255, 208, 32, 255},
    .shadow = 0.30f,
    .night = false,
};

constexpr WarehouseLook kNight = {
    .plank = {62, 50, 44, 255},
    .beam = {150, 84, 42, 255},
    .post = {52, 74, 120, 255},
    .cartons = {{{134, 105, 78, 255}, {121, 93, 68, 255}, {146, 117, 88, 255}, {138, 131, 128, 255}}},
    .tape = {176, 153, 126, 255},
    .zone = {34, 84, 66, 255},
    .zoneMark = {172, 218, 200, 255},
    .door = {62, 70, 92, 255},
    .window = {66, 104, 168, 255},
    .paint = {190, 150, 34, 255},
    .body = {255, 138, 0, 255},
    .orderWaiting = {255, 98, 40, 255},
    .orderTaken = {255, 208, 32, 255},
    .shadow = 0.42f,
    .night = true,
};

constexpr Color kDark = {42, 45, 51, 255};
constexpr Color kMetal = {158, 165, 175, 255};
constexpr Color kHeadlight = {255, 244, 216, 255};
constexpr Color kDockLight = {255, 180, 96, 255};
constexpr Color kChargerLight = {74, 150, 255, 255};
constexpr Color kPaper = {248, 246, 240, 255};  // labels

constexpr const char* kDropOffWords = "DROP OFF";  // painted on the floor
constexpr float kWordsSize = 1.24f;                // in cells
constexpr float kSmallestWords = 8;                // smaller than this many pixels is unreadable

// Status lights, the ring round a robot.
constexpr Color kRingFree = {70, 196, 255, 255};
constexpr Color kRingCarrying = {255, 240, 200, 255};
constexpr Color kRingCharging = {61, 235, 122, 255};

// The same random-looking number every time for the same cell, from 0 to 1, so boxes don't jump.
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

// With batteries off, a charging station is just the wall it is set in.
bool isWall(const WarehouseView& view, int x, int y) {
    const Cell cell = cellAt(view.map, x, y);
    return cell == Cell::Wall || (cell == Cell::Charger && !view.battery);
}

// A shelf in a rack that runs across the map instead of up and down.
bool runsAcross(const Map& map, int x, int y) {
    const auto shelf = [&](int cx, int cy) { return cellAt(map, cx, cy) == Cell::Shelf; };
    return !shelf(x, y - 1) && !shelf(x, y + 1) && (shelf(x - 1, y) || shelf(x + 1, y));
}

Color darker(Color colour, float amount) { return ColorBrightness(colour, -amount); }

// Light on the floor: bright in the middle, nothing at the edge. Draw it in additive mode.
void drawGlow(Vector2 middle, float radius, Color colour, float power) {
    DrawCircleGradient(middle, radius, Fade(colour, power), Fade(colour, 0));
}

// The beam of a robot's headlights, fading out ahead and to the sides. Looks along +y, so turn
// it with the matrix.
void drawBeam(float length, float halfWidth, Color colour, float power) {
    constexpr int kRays = 32;
    const auto corner = [&](int i) {
        const float angle = (static_cast<float>(i) / kRays * 2 - 1) * std::atan2(halfWidth, length);
        return Vector2{std::sin(angle) * length, std::cos(angle) * length};
    };
    const auto brightness = [&](int i) {  // full in the middle, none on the outer rays
        const float side = std::abs(static_cast<float>(i) / kRays * 2 - 1);
        return static_cast<unsigned char>(255 * power * (1 - side * side));
    };
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < kRays; ++i) {
        const Vector2 a = corner(i);
        const Vector2 b = corner(i + 1);
        rlColor4ub(colour.r, colour.g, colour.b,
                   static_cast<unsigned char>((brightness(i) + brightness(i + 1)) / 2));
        rlVertex2f(0, 0);
        rlColor4ub(colour.r, colour.g, colour.b, 0);
        rlVertex2f(a.x, a.y);
        rlVertex2f(b.x, b.y);
    }
    rlEnd();
}

// Sides of the map with loading doors or windows.
enum class Side { North, South, West, East };

// The middles of the loading doors, along the top of the map: where three cells in a row are wall.
std::vector<float> doorsOf(const WarehouseView& view) {
    std::vector<float> middles;
    const int doors = std::max(1, view.map.width() / 7);
    for (int i = 0; i < doors; ++i) {
        const float middle = (static_cast<float>(i) + 0.5f) * static_cast<float>(view.map.width()) /
                             static_cast<float>(doors);
        bool wall = true;
        for (int x = static_cast<int>(std::floor(middle - 1.5f)); x < static_cast<int>(std::ceil(middle + 1.5f)); ++x) {
            wall = wall && view.map.contains(x, 0) && isWall(view, x, 0);
        }
        if (wall) {
            middles.push_back(middle);
        }
    }
    return middles;
}

// The biggest rectangle of drop-off cells among `cells`, which is one drop-off area.
struct CellBox {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int size() const { return width * height; }
};
CellBox biggestBox(const Map& map, const std::vector<GridPos>& cells) {
    CellBox best;
    for (const GridPos& corner : cells) {  // the top left corner; try every height below it
        int width = map.width();
        for (int height = 1; cellAt(map, corner.x, corner.y + height - 1) == Cell::DropOff; ++height) {
            int row = 0;
            while (row < width && cellAt(map, corner.x + row, corner.y + height - 1) == Cell::DropOff) {
                ++row;
            }
            width = row;
            const CellBox box{corner.x, corner.y, width, height};
            if (box.size() > best.size()) {
                best = box;
            }
        }
    }
    return best;
}

// The drop-off cells in groups that hang together: every group is one painted area.
std::vector<std::vector<GridPos>> dropOffAreas(const Map& map) {
    std::vector<std::vector<GridPos>> areas;
    std::vector<bool> seen(static_cast<std::size_t>(map.width() * map.height()), false);
    const auto visit = [&](std::vector<GridPos>& area, int x, int y) {
        if (cellAt(map, x, y) != Cell::DropOff) {
            return;
        }
        const auto index = static_cast<std::size_t>(y * map.width() + x);
        if (!seen[index]) {
            seen[index] = true;
            area.push_back({x, y});
        }
    };
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            std::vector<GridPos> area;
            visit(area, x, y);
            for (std::size_t i = 0; i < area.size(); ++i) {  // grows while we walk through it
                const GridPos p = area[i];
                visit(area, p.x - 1, p.y);
                visit(area, p.x + 1, p.y);
                visit(area, p.x, p.y - 1);
                visit(area, p.x, p.y + 1);
            }
            if (!area.empty()) {
                areas.push_back(std::move(area));
            }
        }
    }
    return areas;
}

// Which way a robot wants to look, in degrees: where it drives, or if it waits, where it will go
// next. 0 = down the map; the screen's y points down too. No value: it can stay as it is.
std::optional<float> headingOf(const Agent& agent) {
    const GridPos from = agent.previous;
    GridPos to = agent.current;
    if (from == to && agent.nextStep < agent.path.size()) {
        to = agent.path[agent.nextStep];
    }
    if (from == to) {
        return std::nullopt;
    }
    return -std::atan2(static_cast<float>(to.x - from.x), static_cast<float>(to.y - from.y)) * RAD2DEG;
}

}  // namespace

const WarehouseLook& warehouseLookFor(Shift shift) {
    return shift == Shift::Night ? kNight : kDay;
}

WarehouseRenderer::WarehouseRenderer(const Theme& theme, const WarehouseLook& look)
    : Renderer(theme), look_(look) {
    // Two sizes of noise: big stains and fine grain. Black, with the noise as its alpha.
    constexpr int kSize = 256;
    Image stains = GenImagePerlinNoise(kSize, kSize, 0, 0, 5);
    Image grain = GenImagePerlinNoise(kSize, kSize, 90, 40, 28);
    Image image = GenImageColor(kSize, kSize, BLANK);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const int big = GetImageColor(stains, x, y).r;
            const int fine = GetImageColor(grain, x, y).r;
            const int alpha = std::clamp((big + fine) / 2 - 80, 0, 100) / 6;
            ImageDrawPixel(&image, x, y, {0, 0, 0, static_cast<unsigned char>(alpha)});
        }
    }
    concrete_ = LoadTextureFromImage(image);
    SetTextureFilter(concrete_, TEXTURE_FILTER_BILINEAR);
    UnloadImage(image);
    UnloadImage(grain);
    UnloadImage(stains);

    // Big, with smaller copies (mipmaps), because the words can have any size. Only their letters.
    // Without the file, raylib gives its own font.
    int count = 0;
    int* letters = LoadCodepoints(kDropOffWords, &count);
    paintFont_ = LoadFontEx("assets/fonts/JetBrainsMono-Bold.ttf", 128, letters, count);
    UnloadCodepoints(letters);
    GenTextureMipmaps(&paintFont_.texture);
    SetTextureFilter(paintFont_.texture, TEXTURE_FILTER_TRILINEAR);
}

WarehouseRenderer::~WarehouseRenderer() {
    UnloadTexture(concrete_);
    UnloadFont(paintFont_);
}

// Concrete slabs, and what lies flat on them: charging pads and hazard tape.
void WarehouseRenderer::drawFloor(const WarehouseView& view, const MapLayout& at) const {
    const Map& map = view.map;
    const float s = static_cast<float>(at.cellSize);
    const float width = s * static_cast<float>(map.width());
    const float height = s * static_cast<float>(map.height());
    const float left = static_cast<float>(at.left);
    const float top = static_cast<float>(at.top);

    DrawRectangleRec({left, top, width, height}, theme_.floor);
    DrawTexturePro(concrete_, {0, 0, 256, 256}, {left, top, width, height}, {0, 0}, 0, WHITE);
    constexpr int kSlab = 4;  // cells
    const Color joint = Fade(BLACK, look_.night ? 0.22f : 0.13f);
    for (int x = kSlab; x < map.width(); x += kSlab) {
        DrawRectangleRec({left + s * static_cast<float>(x) - 0.5f, top, 1, height}, joint);
    }
    for (int y = kSlab; y < map.height(); y += kSlab) {
        DrawRectangleRec({left, top + s * static_cast<float>(y) - 0.5f, width, 1}, joint);
    }

    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const float cx = left + s * static_cast<float>(x);
            const float cy = top + s * static_cast<float>(y);
            const Cell cell = map.at(x, y);
            if (cell == Cell::Charger && view.battery) {
                DrawRectangleRec({cx + s * 0.04f, cy + s * 0.04f, s * 0.92f, s * 0.92f},
                                 theme_.charger);
                drawBolt({cx + s / 2, cy + s / 2}, s);
            } else if (cell == Cell::NoAccess) {
                drawNoAccess(map, {x, y}, at);
            }
        }
    }
}

// Where parcels are dropped off: a painted area with a line round it and words on it. Just paint,
// so it fits any way of handing over a parcel, and robots can drive over it anywhere.
void WarehouseRenderer::drawDropOffs(const Map& map, const MapLayout& at) const {
    const float s = static_cast<float>(at.cellSize);
    for (const std::vector<GridPos>& area : dropOffAreas(map)) {
        for (const GridPos& p : area) {
            const float cx = static_cast<float>(at.left) + s * static_cast<float>(p.x);
            const float cy = static_cast<float>(at.top) + s * static_cast<float>(p.y);
            const float edge = std::max(1.0f, std::round(s * 0.09f));
            const auto ends = [&](int x, int y) { return cellAt(map, x, y) != Cell::DropOff; };
            DrawRectangleRec({cx, cy, s, s}, look_.zone);
            if (ends(p.x, p.y - 1)) DrawRectangleRec({cx, cy, s, edge}, look_.zoneMark);
            if (ends(p.x, p.y + 1)) DrawRectangleRec({cx, cy + s - edge, s, edge}, look_.zoneMark);
            if (ends(p.x - 1, p.y)) DrawRectangleRec({cx, cy, edge, s}, look_.zoneMark);
            if (ends(p.x + 1, p.y)) DrawRectangleRec({cx + s - edge, cy, edge, s}, look_.zoneMark);
        }

        // The words lie along the biggest rectangle in the area. They always have the same size, like
        // a stencil, and are repeated in a bigger area. Only one that is too narrow makes them smaller.
        const CellBox box = biggestBox(map, area);
        const bool down = box.height > box.width;
        const float length = s * static_cast<float>(down ? box.height : box.width);
        const float room = s * static_cast<float>(down ? box.width : box.height);
        const float wordsPerSize = MeasureTextEx(paintFont_, kDropOffWords, 100, 0).x / 100;
        const float size = std::min({s * kWordsSize, room * 0.62f, length * 0.8f / wordsPerSize});
        if (size < s * 0.5f || size < kSmallestWords) {  // no room to read them: a box on every cell
            for (const GridPos& p : area) {
                drawBoxMark(at.centre(static_cast<float>(p.x), static_cast<float>(p.y)), s);
            }
            continue;
        }
        const Vector2 words{size * wordsPerSize, size};
        const int times = std::max(1, static_cast<int>(length / (words.x * 1.6f)));
        const int rows = std::max(1, static_cast<int>(room / (size * 3.2f)));
        for (int i = 0; i < times * rows; ++i) {
            const float along = length * (static_cast<float>(i % times) + 0.5f) / static_cast<float>(times);
            const float across = room * (static_cast<float>(i / times) + 0.5f) / static_cast<float>(rows);
            const Vector2 middle{
                static_cast<float>(at.left) + s * static_cast<float>(box.x) + (down ? across : along),
                static_cast<float>(at.top) + s * static_cast<float>(box.y) + (down ? along : across)};
            DrawTextPro(paintFont_, kDropOffWords, middle, {words.x / 2, words.y / 2}, down ? 90.0f : 0.0f,
                        size, 0, look_.zoneMark);
        }
    }
}

// A cardboard box, painted on the floor of a drop-off area. size: of the cell.
void WarehouseRenderer::drawBoxMark(Vector2 middle, float size) const {
    const float half = size * 0.23f;
    const float line = std::max(1.0f, size * 0.07f);
    DrawRectangleLinesEx({middle.x - half, middle.y - half, 2 * half, 2 * half}, line, look_.zoneMark);
    DrawRectangleRec({middle.x - line / 2, middle.y - half, line, half}, look_.zoneMark);
}

// A yellow line round each block of shelves. Every floor cell draws the piece that lies in it, so
// a block can have any shape and the line never runs through things or across an aisle.
void WarehouseRenderer::drawFloorLines(const Map& map, const MapLayout& at) const {
    const float s = static_cast<float>(at.cellSize);
    // Whole pixels, or some lines come out thicker than others.
    const float thick = std::max(1.0f, std::round(s * 0.07f));
    const float near = std::round(s * 0.28f);  // from the shelves; two blocks can share an aisle
    const float far = s - near - thick;
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) != Cell::Floor) {
                continue;
            }
            const auto shelf = [&](int dx, int dy) {
                return cellAt(map, x + dx, y + dy) == Cell::Shelf;
            };
            const auto line = [&](float x0, float y0, float x1, float y1) {
                DrawRectangleRec({static_cast<float>(at.left) + s * static_cast<float>(x) + x0,
                                  static_cast<float>(at.top) + s * static_cast<float>(y) + y0, x1 - x0,
                                  y1 - y0},
                                 look_.paint);
            };
            // Next to a shelf: a line along it, up to the next line if there is a shelf there too.
            const float left = shelf(-1, 0) ? near : 0;
            const float right = shelf(1, 0) ? s - near : s;
            const float top = shelf(0, -1) ? near : 0;
            const float bottom = shelf(0, 1) ? s - near : s;
            if (shelf(-1, 0)) line(near, top, near + thick, bottom);
            if (shelf(1, 0)) line(far, top, far + thick, bottom);
            if (shelf(0, -1)) line(left, near, right, near + thick);
            if (shelf(0, 1)) line(left, far, right, far + thick);
            // A shelf that only touches a corner of this cell: the line goes round it here.
            for (const int dy : {-1, 1}) {
                for (const int dx : {-1, 1}) {
                    if (shelf(dx, dy) && !shelf(dx, 0) && !shelf(0, dy)) {
                        const float cx = dx < 0 ? near : far;
                        const float cy = dy < 0 ? near : far;
                        line(dx < 0 ? 0 : cx, cy, dx < 0 ? cx + thick : s, cy + thick);
                        line(cx, dy < 0 ? 0 : cy, cx + thick, dy < 0 ? cy + thick : s);
                    }
                }
            }
        }
    }
}

// Racks and walls throw a shadow to the right and down. Drawn cell by cell on the low cells, so
// two shadows never lie on top of each other and get darker there.
void WarehouseRenderer::drawShadows(const WarehouseView& view, const MapLayout& at) const {
    const Map& map = view.map;
    const float s = static_cast<float>(at.cellSize);
    const auto tall = [&](int x, int y) {
        return map.contains(x, y) && (map.at(x, y) == Cell::Shelf || isWall(view, x, y));
    };
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (tall(x, y)) {
                continue;
            }
            const bool west = tall(x - 1, y);
            const bool north = tall(x, y - 1);
            const bool corner = tall(x - 1, y - 1);
            const float cx = static_cast<float>(at.left) + s * static_cast<float>(x);
            const float cy = static_cast<float>(at.top) + s * static_cast<float>(y);
            // Faint layers, each a bit wider than the last, make the edge soft.
            constexpr int kLayers = 8;
            for (int layer = 0; layer < kLayers; ++layer) {
                const float d = s * (0.2f + 0.025f * static_cast<float>(layer));
                const Color shade = Fade(BLACK, look_.shadow / kLayers);
                if (north) {  // it starts a bit to the right if nothing to the left goes on
                    const float from = corner || west ? 0 : d;
                    DrawRectangleRec({cx + from, cy, s - from, d}, shade);
                }
                if (west) {
                    const float from = north || !corner ? d : 0;
                    DrawRectangleRec({cx, cy + from, d, s - from}, shade);
                }
                if (corner && !north && !west) {
                    DrawRectangleRec({cx, cy, d, d}, shade);
                }
            }
        }
    }
}

// Night shift: pools of light on the floor, under everything that stands on it.
void WarehouseRenderer::drawFloorLights(const WarehouseView& view, const MapLayout& at) const {
    const Map& map = view.map;
    const float s = static_cast<float>(at.cellSize);
    BeginBlendMode(BLEND_ADDITIVE);
    for (const float middle : doorsOf(view)) {
        drawGlow(at.centre(middle - 0.5f, 0.9f), s * 3.2f, kDockLight, 0.42f);
    }
    for (int y = 0; view.battery && y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) == Cell::Charger) {
                drawGlow(at.centre(static_cast<float>(x), static_cast<float>(y)), s * 1.9f,
                         kChargerLight, 0.35f);
            }
        }
    }
    // One light per shelf, however many orders it holds. In a rush hour every shelf has one, so
    // they are weak enough to add up without turning the floor white.
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const int order = view.orders[static_cast<std::size_t>(y * map.width() + x)];
            if (order != 0) {
                drawGlow(at.centre(static_cast<float>(x), static_cast<float>(y)), s * 1.6f,
                         order == 2 ? look_.orderWaiting : look_.orderTaken, 0.17f);
            }
        }
    }
    for (const RobotView& robot : view.robots) {
        if (robot.agent->state == AgentState::Broken) {
            continue;
        }
        rlPushMatrix();
        rlTranslatef(robot.middle.x, robot.middle.y, 0);
        rlRotatef(robot.yaw, 0, 0, 1);
        rlTranslatef(0, s * 0.2f, 0);
        drawBeam(s * 3.4f, s * 1.5f, kHeadlight, 0.6f);
        rlPopMatrix();
        drawGlow(robot.middle, s * 1.2f, kRingFree, 0.22f);
    }
    EndBlendMode();
}

// One cardboard box from above: lighter where the light comes from, tape over the middle.
void WarehouseRenderer::drawCarton(Rectangle box, Color colour, bool tapeAcross) const {
    const float edge = std::max(1.0f, std::min(box.width, box.height) * 0.07f);
    const Color light = ColorBrightness(colour, look_.night ? 0.12f : 0.22f);
    const Color dark = darker(colour, 0.28f);
    DrawRectangleRec({box.x + edge, box.y + edge, box.width, box.height}, Fade(BLACK, look_.shadow));
    DrawRectangleRec(box, colour);
    const Color tape = Fade(look_.tape, 0.8f);
    if (tapeAcross) {
        DrawRectangleRec({box.x, box.y + box.height * 0.42f, box.width, box.height * 0.16f}, tape);
    } else {
        DrawRectangleRec({box.x + box.width * 0.42f, box.y, box.width * 0.16f, box.height}, tape);
    }
    DrawRectangleRec({box.x, box.y, box.width, edge}, light);
    DrawRectangleRec({box.x, box.y, edge, box.height}, light);
    DrawRectangleRec({box.x, box.y + box.height - edge, box.width, edge}, dark);
    DrawRectangleRec({box.x + box.width - edge, box.y, edge, box.height}, dark);
}

// One cell of rack from above: planks, orange beams along both sides, blue posts every second
// cell, and the boxes on it. order: 0 = none, 1 = a robot is coming, 2 = nobody has taken it yet.
void WarehouseRenderer::drawRack(const WarehouseView& view, GridPos cell, const MapLayout& at,
                                 int order) const {
    const Map& map = view.map;
    const float s = static_cast<float>(at.cellSize);
    const float left = static_cast<float>(at.left) + s * static_cast<float>(cell.x);
    const float top = static_cast<float>(at.top) + s * static_cast<float>(cell.y);
    const bool across = runsAcross(map, cell.x, cell.y);
    // Drawn as if the rack runs down the map; this turns it for one that runs across.
    const auto part = [&](float aside, float along, float wide, float length) {
        return across ? Rectangle{left + along * s, top + aside * s, length * s, wide * s}
                      : Rectangle{left + aside * s, top + along * s, wide * s, length * s};
    };
    const auto isShelf = [&](int step) {
        return cellAt(map, across ? cell.x + step : cell.x, across ? cell.y : cell.y + step) ==
               Cell::Shelf;
    };

    DrawRectangleRec(part(0.04f, 0, 0.92f, 1), look_.plank);
    DrawRectangleRec(part(0.04f, 0, 0.92f, 0.03f), darker(look_.plank, 0.3f));

    // Popular shelves have darker boxes, by the same rule as in the flat themes.
    const float popular =
        0.6f * view.popular[static_cast<std::size_t>(cell.y * map.width() + cell.x)];
    const auto carton = [&](int which, float along, float wide, float length) {
        const auto shade = static_cast<std::size_t>(hashOf(cell.x, cell.y, which + 100) * 4) % 4;
        Color colour = darker(look_.cartons[shade], popular);
        if (order != 0) {
            colour = order == 2 ? look_.orderWaiting : look_.orderTaken;
        }
        const float aside = 0.5f - wide / 2 + 0.05f * (hashOf(cell.x, cell.y, which + 200) - 0.5f);
        drawCarton(part(aside, along, wide, length), colour, across);
    };
    const float kind = hashOf(cell.x, cell.y, 3);
    if (kind < 0.45f) {
        carton(0, 0.1f, 0.72f, 0.8f);
    } else if (kind < 0.9f || order != 0) {
        const float split = 0.34f + 0.22f * hashOf(cell.x, cell.y, 4);
        carton(0, 0.07f, 0.70f, split);
        carton(1, 0.12f + split, 0.62f, 0.81f - split);
    } else {  // room for one more
        carton(0, 0.12f, 0.6f, 0.42f);
    }

    for (const float aside : {0.02f, 0.89f}) {
        DrawRectangleRec(part(aside, 0, 0.09f, 1), look_.beam);
        DrawRectangleRec(part(aside + 0.06f, 0, 0.03f, 1), darker(look_.beam, 0.25f));
    }
    int fromStart = 0;
    while (isShelf(-1 - fromStart)) {
        ++fromStart;
    }
    for (const float aside : {0.0f, 0.86f}) {
        if (fromStart % 2 == 0) {
            DrawRectangleRec(part(aside, 0, 0.14f, 0.12f), look_.post);
        }
        if (!isShelf(1)) {
            DrawRectangleRec(part(aside, 0.88f, 0.14f, 0.12f), look_.post);
        }
    }
}

// The tops of the walls, with loading doors at the top of the map and windows on the other sides.
void WarehouseRenderer::drawWalls(const WarehouseView& view, const MapLayout& at) const {
    const Map& map = view.map;
    const float s = static_cast<float>(at.cellSize);
    const float line = std::max(1.0f, s * 0.06f);
    const Color light = ColorBrightness(theme_.wall, look_.night ? 0.10f : 0.5f);
    const Color dark = darker(theme_.wall, 0.22f);
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (!isWall(view, x, y)) {
                continue;
            }
            const float cx = static_cast<float>(at.left) + s * static_cast<float>(x);
            const float cy = static_cast<float>(at.top) + s * static_cast<float>(y);
            DrawRectangleRec({cx, cy, s, s}, theme_.wall);
            // Joints between the wall panels, every second cell.
            const Color joint = Fade(BLACK, 0.10f);
            const bool alongX = isWall(view, x - 1, y) && map.contains(x - 1, y);
            if (alongX && x % 2 == 0) {
                DrawRectangleRec({cx, cy, 1, s}, joint);
            }
            if (!alongX && y % 2 == 0) {
                DrawRectangleRec({cx, cy, s, 1}, joint);
            }
            // Edges: light on the top and left, dark on the other sides.
            const auto open = [&](int nx, int ny) { return !map.contains(nx, ny) || !isWall(view, nx, ny); };
            if (open(x, y + 1)) DrawRectangleRec({cx, cy + s - line, s, line}, dark);
            if (open(x + 1, y)) DrawRectangleRec({cx + s - line, cy, line, s}, dark);
            if (open(x, y - 1)) DrawRectangleRec({cx, cy, s, line}, light);
            if (open(x - 1, y)) DrawRectangleRec({cx, cy, line, s}, light);
        }
    }

    // A box on the wall of one side, `along` it and `deep` from its outer edge to the inner one.
    const float w = static_cast<float>(map.width());
    const float h = static_cast<float>(map.height());
    const auto onSide = [&](Side side, float along, float deep, float length, float thick) {
        const float left = static_cast<float>(at.left);
        const float top = static_cast<float>(at.top);
        switch (side) {
            case Side::North:
                return Rectangle{left + along * s, top + deep * s, length * s, thick * s};
            case Side::South:
                return Rectangle{left + along * s, top + (h - deep - thick) * s, length * s, thick * s};
            case Side::West:
                return Rectangle{left + deep * s, top + along * s, thick * s, length * s};
            case Side::East:
                return Rectangle{left + (w - deep - thick) * s, top + along * s, thick * s, length * s};
        }
        return Rectangle{};
    };
    // Is this stretch of the side all wall?
    const auto solid = [&](Side side, float from, float to) {
        for (int i = static_cast<int>(std::floor(from)); i < static_cast<int>(std::ceil(to)); ++i) {
            const GridPos p = side == Side::North   ? GridPos{i, 0}
                              : side == Side::South ? GridPos{i, map.height() - 1}
                              : side == Side::West  ? GridPos{0, i}
                                                    : GridPos{map.width() - 1, i};
            if (!map.contains(p.x, p.y) || !isWall(view, p.x, p.y)) {
                return false;
            }
        }
        return true;
    };
    for (const Side side : {Side::North, Side::South, Side::West, Side::East}) {
        const bool alongX = side == Side::North || side == Side::South;
        const int length = alongX ? map.width() : map.height();
        if (side == Side::North) {
            for (const float middle : doorsOf(view)) {
                const float start = middle - 1.5f;
                DrawRectangleRec(onSide(side, start, 0.34f, 3, 0.66f), look_.door);
                for (int k = 0; k < 4; ++k) {  // the slats of a rolling door
                    DrawRectangleRec(onSide(side, start, 0.34f + 0.165f * static_cast<float>(k), 3, 0.04f),
                                     darker(look_.door, 0.35f));
                }
                DrawRectangleRec(onSide(side, start - 0.16f, 0.3f, 0.18f, 0.7f), look_.paint);
                DrawRectangleRec(onSide(side, start + 2.98f, 0.3f, 0.18f, 0.7f), look_.paint);
                if (look_.night) {
                    DrawRectangleRec(onSide(side, middle - 0.6f, 0.86f, 1.2f, 0.14f), kHeadlight);
                }
            }
        } else {
            const int windows = std::max(1, length / 6);
            for (int i = 0; i < windows; ++i) {
                const float start = (static_cast<float>(i) + 0.5f) * static_cast<float>(length) /
                                        static_cast<float>(windows) - 1.2f;
                if (solid(side, start, start + 2.4f)) {
                    DrawRectangleRec(onSide(side, start, 0.36f, 2.4f, 0.28f), look_.window);
                    DrawRectangleRec(onSide(side, start + 1.16f, 0.36f, 0.08f, 0.28f), theme_.wall);
                }
            }
        }
    }
}

// Turns each robot smoothly towards where it wants to look.
void WarehouseRenderer::updateYaws(const Simulation& sim) const {
    const float share = 1 - std::exp(-GetFrameTime() * 14);
    for (const Agent& agent : sim.agents()) {
        float& yaw = yaws_[agent.id];
        if (const std::optional<float> wanted = headingOf(agent)) {
            yaw += std::remainder(*wanted - yaw, 360.0f) * share;  // the short way round
        }
    }
}

void WarehouseRenderer::drawRobotAt(Vector2 middle, float size, float yaw, const Agent& agent,
                                    bool low) const {
    const bool broken = agent.state == AgentState::Broken;
    const Color body = broken ? kBrokenColour : agent.blocked ? kBlockedColour : look_.body;
    Color ring = kRingFree;
    if (broken) {
        ring = kDark;
    } else if (agent.blocked || low) {
        ring = {255, 60, 60, 255};
    } else if (agent.isCarrying()) {
        ring = kRingCarrying;
    } else if (agent.state == AgentState::Charging) {
        ring = kRingCharging;
    }

    // From here on, 1 is the size of a cell and +y is ahead.
    const auto turned = [&](Vector2 offset) {
        rlPushMatrix();
        rlTranslatef(middle.x + offset.x * size, middle.y + offset.y * size, 0);
        rlRotatef(yaw, 0, 0, 1);
        rlScalef(size, size, 1);
    };
    turned({0.08f, 0.1f});  // the shadow falls the same way whichever way the robot looks
    DrawRectangleRounded({-0.42f, -0.45f, 0.84f, 0.90f}, 0.3f, 4, Fade(BLACK, look_.shadow));
    rlPopMatrix();

    turned({0, 0});
    for (const float side : {-0.45f, 0.35f}) {
        DrawRectangleRec({side, -0.16f, 0.1f, 0.32f}, kDark);  // wheels
    }
    DrawRectangleRounded({-0.42f, -0.46f, 0.84f, 0.92f}, 0.3f, 4, ring);
    DrawRectangleRounded({-0.37f, -0.41f, 0.74f, 0.82f}, 0.28f, 4, darker(body, 0.18f));
    DrawRectangleRounded({-0.35f, -0.40f, 0.70f, 0.76f}, 0.28f, 4, body);
    DrawRectangleRec({-0.24f, 0.31f, 0.48f, 0.09f}, kDark);  // the front, with its two lights
    for (const float side : {-0.20f, 0.08f}) {
        DrawRectangleRec({side, 0.325f, 0.12f, 0.06f}, broken ? kBrokenColour : kHeadlight);
    }
    if (agent.isCarrying()) {
        DrawRectangleRec({-0.25f, -0.28f, 0.56f, 0.56f}, Fade(BLACK, look_.shadow));
        // By day and night the same: what a robot carries has to stand out.
        const Color cargo = kDay.cartons[0];
        DrawRectangleRec({-0.28f, -0.32f, 0.56f, 0.56f}, darker(cargo, 0.3f));
        DrawRectangleRec({-0.255f, -0.295f, 0.51f, 0.51f}, cargo);
        DrawRectangleRec({-0.05f, -0.32f, 0.1f, 0.56f}, kDay.tape);
        DrawRectangleRec({0.1f, 0.05f, 0.11f, 0.11f}, kPaper);
    } else {
        DrawCircleV({0, -0.03f}, 0.25f, kDark);  // the plate that lifts a box
        DrawCircleV({0, -0.03f}, 0.2f, kMetal);
        DrawCircleV({0, -0.03f}, 0.06f, darker(kMetal, 0.3f));
    }
    rlPopMatrix();

    if (broken) {  // an upright warning sign, whichever way the robot stopped
        const auto point = [&](float x, float y) {
            return Vector2{middle.x + x * size, middle.y + y * size};
        };
        DrawTriangle(point(0, -0.36f), point(-0.36f, 0.27f), point(0.36f, 0.27f), kDark);
        DrawTriangle(point(0, -0.26f), point(-0.27f, 0.22f), point(0.27f, 0.22f),
                     {255, 210, 31, 255});
        DrawRectangleRec({middle.x - 0.035f * size, middle.y - 0.1f * size, 0.07f * size,
                          0.17f * size}, kDark);
        DrawRectangleRec({middle.x - 0.035f * size, middle.y + 0.11f * size, 0.07f * size,
                          0.07f * size}, kDark);
    }
}

// Everything but the robots themselves, from the floor up.
void WarehouseRenderer::drawWarehouse(const WarehouseView& view, const MapLayout& at) const {
    const Map& map = view.map;
    const float size = static_cast<float>(at.cellSize);
    const auto orderAt = [&](int x, int y) {
        return view.orders[static_cast<std::size_t>(y * map.width() + x)];
    };
    drawFloor(view, at);
    drawDropOffs(map, at);
    drawFloorLines(map, at);
    drawShadows(view, at);
    if (look_.night) {
        drawFloorLights(view, at);
    }

    for (const RobotView& robot : view.robots) {
        for (std::size_t i = robot.agent->nextStep; i < robot.agent->path.size(); ++i) {
            const GridPos p = robot.agent->path[i];
            DrawCircleV(at.centre(static_cast<float>(p.x), static_cast<float>(p.y)),
                        std::max(2.0f, size * 0.09f), theme_.route);
        }
    }

    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) == Cell::Shelf) {
                drawRack(view, {x, y}, at, orderAt(x, y));
            }
        }
    }
    drawWalls(view, at);

    // Orders: a frame round the shelf, which pulses once a second while nobody has taken it.
    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(GetTime() * 2 * PI));
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const int order = orderAt(x, y);
            if (order == 0) {
                continue;
            }
            const Color colour = order == 2 ? look_.orderWaiting : look_.orderTaken;
            const float grow = order == 2 ? size * 0.12f * pulse : 0;
            const Rectangle frame{static_cast<float>(at.left) + size * static_cast<float>(x) - grow,
                                  static_cast<float>(at.top) + size * static_cast<float>(y) - grow,
                                  size + 2 * grow, size + 2 * grow};
            DrawRectangleLinesEx(frame, std::max(1.5f, size * 0.08f), colour);
            if (look_.night) {
                BeginBlendMode(BLEND_ADDITIVE);
                drawGlow(at.centre(static_cast<float>(x), static_cast<float>(y)), size * 1.1f, colour,
                         0.14f + 0.08f * pulse);
                EndBlendMode();
            }
        }
    }
}

void WarehouseRenderer::draw(const Simulation& sim, float alpha, Rectangle area) const {
    const Map& map = sim.map();
    const MapLayout at = layout(map, area);
    const float size = static_cast<float>(at.cellSize);
    updateYaws(sim);

    WarehouseView view(map);
    view.battery = sim.batteryOn();
    const auto indexOf = [&](GridPos p) { return static_cast<std::size_t>(p.y * map.width() + p.x); };
    // A shelf can hold several orders: one nobody has taken yet is the one to show.
    for (const Order& order : sim.orders()) {
        if (order.status != OrderStatus::PickedUp) {  // picked up: it has left the shelf
            int& shown = view.orders[indexOf(order.shelf)];
            shown = std::max(shown, order.status == OrderStatus::Waiting ? 2 : 1);
        }
    }
    for (int y = 0; sim.popularShelvesOn() && y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const int rank = sim.popularityRank({x, y});
            if (rank > 0) {  // 0: not a shelf, or one that gets no orders
                view.popular[indexOf({x, y})] =
                    static_cast<float>(1 / std::pow(static_cast<double>(rank), sim.shelfSkew()));
            }
        }
    }
    for (const Agent& agent : sim.agents()) {  // between the previous cell and the current one
        const Vector2 middle =
            at.centre(static_cast<float>(agent.previous.x) +
                          static_cast<float>(agent.current.x - agent.previous.x) * alpha,
                      static_cast<float>(agent.previous.y) +
                          static_cast<float>(agent.current.y - agent.previous.y) * alpha);
        view.robots.push_back({&agent, middle, yaws_[agent.id]});
    }

    DrawRectangleRec(area, theme_.background);
    // The building's own shadow, on the ground outside.
    const float drop = std::clamp(size * 0.2f, 3.0f, 7.0f);
    DrawRectangleRec({static_cast<float>(at.left) + drop, static_cast<float>(at.top) + drop,
                      size * static_cast<float>(map.width()),
                      size * static_cast<float>(map.height())},
                     Fade(BLACK, look_.shadow * 0.6f));
    // Clipped, so no light falls on the ground outside, or on the legend.
    beginClip({static_cast<float>(at.left), static_cast<float>(at.top),
               size * static_cast<float>(map.width()), size * static_cast<float>(map.height())});
    drawWarehouse(view, at);
    endClip();

    // The robot under the mouse also shows its battery, so you can see it before it runs low.
    const Agent* hovered = view.battery ? robotUnder(sim, at, mousePosition()) : nullptr;
    for (const RobotView& robot : view.robots) {
        const Agent& agent = *robot.agent;
        const bool low =
            view.battery && sim.batteryLow(agent) && agent.state != AgentState::Charging;
        drawRobotAt(robot.middle, size, robot.yaw, agent, low);
        if (showsBattery(sim, agent) || &agent == hovered) {
            drawBattery(robot.middle, size, static_cast<float>(sim.batteryLevel(agent)), low);
        }
    }
    for (const RobotView& robot : view.robots) {  // last, so no other robot is drawn over it
        if (robot.agent == hovered) {
            drawPercentage(robot.middle, size, sim.batteryLevel(*hovered));
        }
    }

    drawLegend(map, area);
}

void WarehouseRenderer::drawPicture(const Map& map, GridPos picked,
                                    const std::vector<Agent>& agents, Rectangle area) const {
    MapLayout at;
    at.cellSize = static_cast<int>(std::ceil(area.height / static_cast<float>(map.height())));
    at.left = static_cast<int>(area.x);
    at.top = static_cast<int>(area.y);
    WarehouseView view(map);
    view.orders[static_cast<std::size_t>(picked.y * map.width() + picked.x)] = 1;
    for (const Agent& agent : agents) {
        view.robots.push_back({&agent,
                               at.centre(static_cast<float>(agent.current.x),
                                         static_cast<float>(agent.current.y)),
                               headingOf(agent).value_or(0)});
    }
    beginClip(area);  // the last column sticks out
    drawWarehouse(view, at);
    for (const RobotView& robot : view.robots) {
        drawRobotAt(robot.middle, static_cast<float>(at.cellSize), robot.yaw, *robot.agent, false);
    }
    endClip();
}

void WarehouseRenderer::drawLegendIcon(LegendItem item, Vector2 middle, float r) const {
    const auto robot = [&](AgentState state, bool blocked) {
        Agent agent;
        agent.state = state;
        agent.blocked = blocked;
        drawRobotAt(middle, r * 2.3f, 0, agent, false);
    };
    const Rectangle box{middle.x - r, middle.y - r, 2 * r, 2 * r};
    switch (item) {
        case LegendItem::Robot: robot(AgentState::Idle, false); break;
        case LegendItem::Carrying: robot(AgentState::ToDropOff, false); break;
        case LegendItem::Blocked: robot(AgentState::Idle, true); break;
        case LegendItem::Broken: robot(AgentState::Broken, false); break;
        case LegendItem::OrderWaiting: drawCarton(box, look_.orderWaiting, false); break;
        case LegendItem::RobotComing: drawCarton(box, look_.orderTaken, false); break;
        case LegendItem::DropOff:
            DrawRectangleRec(box, look_.zone);
            DrawRectangleLinesEx(box, 1, look_.zoneMark);
            drawBoxMark(middle, 2 * r);
            break;
        case LegendItem::Charger:
        case LegendItem::LowBattery:
        case LegendItem::NoAccess: Renderer::drawLegendIcon(item, middle, r); break;
    }
}

}  // namespace ff
