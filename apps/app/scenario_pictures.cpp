#include "apps/app/scenario_pictures.hpp"

#include <cmath>
#include <vector>

#include "engine/agent.hpp"
#include "engine/map.hpp"
#include "render/renderer.hpp"
#include "render/status_colours.hpp"

namespace ff {

namespace {

// A piece of maps/big_warehouse.txt: the 8 rows at the bottom, from the third column on.
constexpr int kRows = 8;
constexpr int kColumns = 16;
constexpr const char* kPiece[kRows] = {
    "..S..S..S..S..S.",
    "..S..S..S..S..S.",
    "..S..S..S..S..S.",
    "..S..S..S..S..S.",
    "................",
    "................",
    "PPPPPPPPPPPPPPPP",
    "################",
};

Cell cellOf(char letter) {
    switch (letter) {
        case 'S': return Cell::Shelf;
        case 'P': return Cell::DropOff;
        case '#': return Cell::Wall;
        default: return Cell::Floor;
    }
}

}  // namespace

void drawWarehousePicture(Rectangle area, const Theme& theme) {
    const float size = area.height / kRows;
    DrawRectangleRec(area, theme.background);
    const auto drawCell = [&](GridPos p, Color colour) {
        const Rectangle cell{area.x + static_cast<float>(p.x) * size,
                             area.y + static_cast<float>(p.y) * size, size - 1, size - 1};
        DrawRectangleRec(GetCollisionRec(cell, area), colour);  // the last column is cut off
    };
    const auto centre = [&](GridPos p) {
        return Vector2{area.x + (static_cast<float>(p.x) + 0.5f) * size,
                       area.y + (static_cast<float>(p.y) + 0.5f) * size};
    };
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kColumns; ++x) {
            drawCell({x, y}, cellColour(cellOf(kPiece[y][x]), theme));
        }
    }

    // One robot on its way to the shelf with an order, and three others going about their work.
    drawCell({11, 1}, orderColour(OrderStatus::Assigned));
    for (int x = 5; x <= 10; ++x) {
        drawRouteDot(centre({x, 4}), size, theme);
    }
    for (int y = 3; y >= 1; --y) {
        drawRouteDot(centre({10, y}), size, theme);
    }
    const auto robot = [&](GridPos at, AgentState state) {
        Agent agent;
        agent.state = state;
        drawRobot(centre(at), size, agent, theme);
    };
    robot({4, 4}, AgentState::ToPickup);
    robot({1, 2}, AgentState::ToDropOff);
    robot({8, 5}, AgentState::ToDropOff);
    robot({13, 3}, AgentState::Idle);
}

// A city from above: blocks with buildings and streets between them, a depot in the middle, and
// three drones that fly straight to a house. All in the theme's greys, because it isn't there yet.
void drawDronesPicture(Rectangle area, const Theme& theme) {
    // All places below are in a picture of 600 by 312.
    const float s = area.height / 312;
    const auto at = [&](float x, float y) { return Vector2{area.x + x * s, area.y + y * s}; };
    const auto box = [&](float x, float y, float width, float height, Color colour) {
        DrawRectangleRec({area.x + x * s, area.y + y * s, width * s, height * s}, colour);
    };
    const Color street = theme.background;
    const Color block = theme.floor;
    const Color building = theme.control;
    const Color ink = ColorLerp(theme.textMuted, theme.background, 0.25f);

    box(0, 0, 600, 312, street);
    // Five columns and three rows of blocks. The ones at the edge run out of the picture.
    constexpr float kLeft[] = {0, 104, 224, 376, 496};
    constexpr float kWide[] = {84, 100, 132, 100, 104};
    constexpr float kTop[] = {0, 102, 230};
    constexpr float kHigh[] = {82, 108, 82};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 5; ++column) {
            const float x = kLeft[column];
            const float y = kTop[row];
            const float width = kWide[column];
            const float height = kHigh[row];
            box(x, y, width, height, block);
            if (row == 1 && column == 2) {
                continue;  // the depot goes here
            }
            // Three buildings per block; every other block is turned round, so it looks less regular.
            const bool turned = (row + column) % 2 == 1;
            const float wide = (width - 24) * 0.58f;
            const float narrow = (width - 24) - wide;
            const float half = (height - 24) / 2;
            box(x + 8, y + 8, turned ? narrow : wide, height - 16, building);
            const float second = x + 16 + (turned ? narrow : wide);
            box(second, y + 8, turned ? wide : narrow, half, building);
            box(second, y + 16 + half, turned ? wide : narrow, half, building);
        }
    }

    // The depot: a landing pad on a big roof.
    constexpr float kDepotX = 290;
    constexpr float kDepotY = 156;
    box(kDepotX - 44, kDepotY - 36, 88, 72, ink);
    DrawRing(at(kDepotX, kDepotY), 20 * s, 23 * s, 0, 360, 48, block);
    box(kDepotX - 8, kDepotY - 10, 4, 20, block);
    box(kDepotX + 4, kDepotY - 10, 4, 20, block);
    box(kDepotX - 5, kDepotY - 2, 10, 4, block);

    struct Trip {
        Vector2 house;
        float flown;  // how far the drone is, from 0 (depot) to 1 (house)
    };
    constexpr Trip kTrips[] = {{{64, 56}, 0.62f}, {{540, 72}, 0.55f}, {{452, 268}, 0.66f}};
    for (const Trip& trip : kTrips) {
        const float dx = trip.house.x - kDepotX;
        const float dy = trip.house.y - kDepotY;
        const float length = std::sqrt(dx * dx + dy * dy);
        for (float along = 62; along < length - 24; along += 11) {
            DrawCircleV(at(kDepotX + dx * along / length, kDepotY + dy * along / length), 2 * s, ink);
        }
        // The house: a square with a roof on it.
        const Vector2 h = trip.house;
        box(h.x - 16, h.y - 18, 32, 36, block);  // nothing of a building shows round it
        box(h.x - 9, h.y - 1, 18, 13, ink);
        DrawTriangle(at(h.x, h.y - 14), at(h.x - 13, h.y), at(h.x + 13, h.y), ink);

        // The drone: a body, four arms and four rotors.
        const float x = kDepotX + dx * trip.flown;
        const float y = kDepotY + dy * trip.flown;
        DrawCircleV(at(x, y), 21 * s, block);  // so the route doesn't run through it
        for (const float sideX : {-1.0f, 1.0f}) {
            for (const float sideY : {-1.0f, 1.0f}) {
                const Vector2 rotor = at(x + 11 * sideX, y + 11 * sideY);
                DrawLineEx(at(x, y), rotor, 3 * s, theme.textMuted);
                DrawRing(rotor, 5.5f * s, 7.5f * s, 0, 360, 32, theme.textMuted);
            }
        }
        DrawRectangleRounded({area.x + (x - 6) * s, area.y + (y - 6) * s, 12 * s, 12 * s}, 0.4f, 6,
                             theme.textMuted);
    }
}

}  // namespace ff
