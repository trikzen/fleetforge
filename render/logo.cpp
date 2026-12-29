#include "render/logo.hpp"

#include <cmath>

#include "rlgl.h"

namespace ff {

namespace {

// The colours of the realistic robot, the same in the light and the dark theme.
constexpr Color kSkirt = {26, 140, 255, 255};
constexpr Color kBody = {245, 138, 7, 255};
constexpr Color kRing = {42, 34, 38, 255};
constexpr Color kPlate = {185, 191, 202, 255};

// As shares of the text size, worked out from the font file, so that the robot stands on the
// line like the o it replaces.
constexpr float kBaseline = 0.7727f;  // from the top of the text down to the line
constexpr float kMiddle = 0.2087f;    // from that line up to the middle of the robot
constexpr float kSide = 0.447f;       // the robot's width and length

// As shares of the robot's width. web/favicon.svg is the same drawing.
constexpr float kSkirtCorner = 0.242f;
constexpr float kBodySide = 0.887f;
constexpr float kBodyCorner = 0.21f;
constexpr float kRingRadius = 0.323f;
constexpr float kPlateRadius = 0.242f;

// A square with round corners whose edge fades out over one real pixel. raylib's shapes count on the
// graphics card to smooth them (MSAA), which not every window gets, and next to letters a jagged edge
// stands out.
void drawSmoothSquare(Vector2 middle, float side, float radius, Color colour) {
    constexpr int kSteps = 18;  // per round corner
    constexpr int kPoints = 4 * (kSteps + 1);
    const float inside = radius - realPixel() / 2;
    const float outside = radius + realPixel() / 2;
    const float straight = side / 2 - radius;  // from the middle to where a corner's circle has its own
    const auto corner = [&](int i, float distance, unsigned char alpha) {
        const int quarter = i / (kSteps + 1) % 4;
        const float angle = PI / 2 * (static_cast<float>(quarter) +
                                      static_cast<float>(i % (kSteps + 1)) / kSteps);
        const float x = quarter < 2 ? straight : -straight;
        const float y = quarter == 0 || quarter == 3 ? straight : -straight;
        rlColor4ub(colour.r, colour.g, colour.b, alpha);
        rlVertex2f(middle.x + x + distance * std::sin(angle), middle.y + y + distance * std::cos(angle));
    };
    // rlgl is the layer under raylib: here each corner of a triangle can have its own colour, and
    // the graphics card blends between them. Corners go counterclockwise, as always.
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < kPoints; ++i) {
        rlColor4ub(colour.r, colour.g, colour.b, colour.a);
        rlVertex2f(middle.x, middle.y);
        corner(i, inside, colour.a);
        corner(i + 1, inside, colour.a);

        corner(i, inside, colour.a);
        corner(i, outside, 0);
        corner(i + 1, outside, 0);

        corner(i, inside, colour.a);
        corner(i + 1, outside, 0);
        corner(i + 1, inside, colour.a);
    }
    rlEnd();
}

void drawSmoothCircle(Vector2 middle, float radius, Color colour) {
    drawSmoothSquare(middle, 2 * radius, radius, colour);
}

}  // namespace

void drawLogo(Vector2 at, TextStyle style, const Theme& theme) {
    const Vector2 start = onPixel(at);  // where drawText() will put the letters
    const float size = textSize(style);
    drawText("FleetF", start, style, theme.logoText);
    // Measured, not worked out from the size: raylib rounds a letter's width to whole pixels.
    const float before = measureText("FleetF", style).x;
    const float letter = before / 6;
    drawText("rge", {start.x + before + letter, start.y}, style, theme.logoText);

    // raylib rounds the line the letters stand on down to a whole pixel, so the robot follows that.
    const float line = std::floor(kBaseline * size / realPixel()) * realPixel();
    const Vector2 middle{start.x + before + letter / 2, start.y + line - kMiddle * size};
    const float side = kSide * size;
    drawSmoothSquare(middle, side, kSkirtCorner * side, kSkirt);
    drawSmoothSquare(middle, kBodySide * side, kBodyCorner * side, kBody);
    drawSmoothCircle(middle, kRingRadius * side, kRing);
    drawSmoothCircle(middle, kPlateRadius * side, kPlate);
}

Vector2 measureLogo(TextStyle style) { return measureText("FleetForge", style); }

}  // namespace ff
