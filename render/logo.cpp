#include "render/logo.hpp"

#include <cmath>

#include "rlgl.h"

namespace ff {

namespace {

constexpr Color kCircle = {26, 124, 249, 255};
constexpr Color kSquare = {255, 208, 0, 255};

// As shares of the text size, worked out from the font file, so that the circle stands on the
// line like the o it replaces.
constexpr float kBaseline = 0.7727f;  // from the top of the text down to the line
constexpr float kMiddle = 0.2087f;    // from that line up to the middle of the circle
constexpr float kRadius = 0.2235f;
constexpr float kSide = 0.187f;

// A circle whose edge fades out over one real pixel. raylib's circles count on the graphics card to
// smooth them (MSAA), which not every window gets, and next to letters a jagged edge stands out.
void drawSmoothCircle(Vector2 middle, float radius, Color colour) {
    constexpr int kCorners = 72;
    const float inside = radius - realPixel() / 2;
    const float outside = radius + realPixel() / 2;
    const auto corner = [&](int i, float distance, unsigned char alpha) {
        const float angle = 2 * PI * static_cast<float>(i) / kCorners;
        rlColor4ub(colour.r, colour.g, colour.b, alpha);
        rlVertex2f(middle.x + distance * std::sin(angle), middle.y + distance * std::cos(angle));
    };
    // rlgl is the layer under raylib: here each corner of a triangle can have its own colour, and
    // the graphics card blends between them. Corners go counterclockwise, as always.
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < kCorners; ++i) {
        corner(i, 0, colour.a);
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

}  // namespace

void drawLogo(Vector2 at, TextStyle style, const Theme& theme) {
    const Vector2 start = onPixel(at);  // where drawText() will put the letters
    const float size = textSize(style);
    drawText("FleetF", start, style, theme.logoText);
    // Measured, not worked out from the size: raylib rounds a letter's width to whole pixels.
    const float before = measureText("FleetF", style).x;
    const float letter = before / 6;
    drawText("rge", {start.x + before + letter, start.y}, style, theme.logoText);

    // raylib rounds the line the letters stand on down to a whole pixel, so the circle follows that.
    const float line = std::floor(kBaseline * size / realPixel()) * realPixel();
    const Vector2 middle{start.x + before + letter / 2, start.y + line - kMiddle * size};
    drawSmoothCircle(middle, kRadius * size, kCircle);
    // On whole real pixels, so that all four sides are sharp. In the top bar the corners would be
    // rounded by less than a pixel, which only looks like a dent: there it is a plain square.
    const float side = std::round(kSide * size / realPixel()) * realPixel();
    const Vector2 corner = onPixel({middle.x - side / 2, middle.y - side / 2});
    const Rectangle square{corner.x, corner.y, side, side};
    constexpr float kRoundness = 0.23f;  // the corners' radius, as a share of half a side
    if (kRoundness * side / 2 < 1.5f * realPixel()) {
        DrawRectangleRec(square, kSquare);
    } else {
        DrawRectangleRounded(square, kRoundness, 6, kSquare);
    }
}

Vector2 measureLogo(TextStyle style) { return measureText("FleetForge", style); }

}  // namespace ff
