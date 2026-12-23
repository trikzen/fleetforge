#include "apps/app/charts.hpp"

#include <algorithm>
#include <cmath>

#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kLineWidth = 2;
constexpr float kDash = 5;
constexpr float kDashGap = 4;
constexpr float kLabelGap = 8;       // between the labels and the plot
constexpr float kLabelHeight = 16;
constexpr int kMaxTimeSteps = 6;
constexpr double kShortestMinutes = 5;  // a run shorter than this fills only part of the width

std::string wholeNumber(double value) { return std::to_string(std::lround(value)); }

void drawVertical(const Plot& plot, float x, Color colour) {
    constexpr float kDot = 3;
    constexpr float kDotGap = 4;
    for (float y = plot.box.y; y < plot.box.y + plot.box.height; y += kDot + kDotGap) {
        DrawRectangleRec({std::round(x), y, 1, kDot}, colour);
    }
}

// One piece of a dashed line. `along` is how far along the whole line it starts, so the dashes
// carry on from one piece to the next, however short the pieces are.
void drawDashes(Vector2 from, Vector2 to, float& along, Color colour) {
    const float length = std::hypot(to.x - from.x, to.y - from.y);
    const auto at = [&](float distance) {
        const float share = distance / length;
        return Vector2{from.x + share * (to.x - from.x), from.y + share * (to.y - from.y)};
    };
    float done = 0;
    while (done < length) {
        const float inPattern = std::fmod(along + done, kDash + kDashGap);
        const bool dash = inPattern < kDash;
        // Never less than a little, or rounding could keep this loop on the same spot for ever.
        const float left = std::max((dash ? kDash : kDash + kDashGap) - inPattern, 0.01f);
        const float next = std::min(done + left, length);
        if (dash) {
            DrawLineEx(at(done), at(next), kLineWidth, colour);
        }
        done = next;
    }
    along = std::fmod(along + length, kDash + kDashGap);
}

}  // namespace

double highestOf(std::span<const TimelinePoint> points, PointValue value) {
    double highest = 0;
    for (const TimelinePoint& point : points) {
        // std::fmax skips NaN; point.*value reads the chosen number, like offsetof in C.
        highest = std::fmax(highest, point.*value);
    }
    return highest;
}

Plot drawAxes(Rectangle area, double minutes, const Axis& axis, const Theme& theme) {
    // The highest label is the widest, so it decides where the plot starts.
    const float labelWidth = measureText(wholeNumber(axis.top), TextStyle::Small).x;
    const float left = labelWidth + kLabelGap;
    Plot plot;
    plot.box = {area.x + left, area.y + kLabelHeight / 2, area.width - left,
                area.height - kLabelHeight * 1.5f - kLabelGap / 2};
    plot.minutes = std::max(minutes, kShortestMinutes);
    plot.top = axis.top;

    const int rows = static_cast<int>(std::lround(axis.top / axis.step));
    for (int i = 0; i <= rows; ++i) {
        const double value = i * axis.step;
        const float y = std::round(plot.y(value));
        DrawRectangleRec({plot.box.x, y, plot.box.width, 1}, theme.chartGrid);
        const std::string label = wholeNumber(value);
        const Vector2 size = measureText(label, TextStyle::Small);
        drawText(label, {plot.box.x - kLabelGap - size.x, y - size.y / 2}, TextStyle::Small,
                 theme.textMuted);
    }

    const double step = axisFor(plot.minutes, 0, kMaxTimeSteps).step;
    const float labelY = plot.box.y + plot.box.height + kLabelGap / 2;
    for (int i = 0; i * step <= plot.minutes; ++i) {
        const std::string label = wholeNumber(i * step) + (i == 0 ? " min" : "");
        const float width = measureText(label, TextStyle::Small).x;
        // Centred under its minute, but never past the ends of the axis.
        const float x = std::clamp(plot.x(i * step) - width / 2, plot.box.x,
                                   plot.box.x + plot.box.width - width);
        drawText(label, {x, labelY}, TextStyle::Small, theme.textMuted);
    }
    return plot;
}

void drawLine(const Plot& plot, std::span<const TimelinePoint> points, PointValue value,
              LineStyle style, Color colour) {
    // In a long run many points share a pixel column. Those become one upright stroke from their
    // lowest to their highest value: it looks the same, with far fewer lines to draw.
    bool drawing = false;  // false at the start and after a gap: nothing to connect to yet
    Vector2 last{};
    float lowest = 0;
    float highest = 0;
    float along = 0;
    const auto finishColumn = [&] {
        if (drawing && highest - lowest > kLineWidth) {
            DrawLineEx({last.x, lowest}, {last.x, highest}, kLineWidth, colour);
        }
    };
    for (const TimelinePoint& point : points) {
        if (std::isnan(point.*value)) {
            finishColumn();
            drawing = false;
            continue;
        }
        const Vector2 at{plot.x(point.minute), plot.y(point.*value)};
        if (drawing && at.x - last.x < 1) {
            lowest = std::min(lowest, at.y);
            highest = std::max(highest, at.y);
            last.y = at.y;
            continue;
        }
        finishColumn();
        if (!drawing) {
            DrawCircleV(at, kLineWidth / 2, colour);  // a lone point between two gaps shows too
        } else if (style == LineStyle::Dashed) {
            drawDashes(last, at, along, colour);
        } else {
            DrawLineEx(last, at, kLineWidth, colour);
        }
        drawing = true;
        last = at;
        lowest = highest = at.y;
    }
    finishColumn();
}

void drawMarkers(const Plot& plot, std::span<const double> minutes, const std::string& label,
                 Color colour) {
    const float width = measureText(label, TextStyle::Small).x;
    float freeFrom = plot.box.x;  // labels may not cover the axis, or each other
    for (const double minute : minutes) {
        const float x = plot.x(minute);
        if (x > plot.box.x + plot.box.width) {
            continue;  // happened just now: the chart doesn't reach that far yet
        }
        drawVertical(plot, x, colour);
        const float left = x - kLabelGap - width;
        if (left >= freeFrom) {
            drawText(label, {left, plot.box.y + 2}, TextStyle::Small, colour);
        }
        freeFrom = x + kLabelGap;
    }
}

const TimelinePoint* pointUnderMouse(const Plot& plot, std::span<const TimelinePoint> points) {
    const Vector2 mouse = GetMousePosition();
    if (points.empty() || !CheckCollisionPointRec(mouse, plot.box)) {
        return nullptr;
    }
    const double minute = (mouse.x - plot.box.x) / plot.box.width * plot.minutes;
    // Points are in order of time, so this can be a binary search, like bsearch() in C. It gives
    // the first point at or after the mouse; the one before it may be closer.
    const auto after = std::lower_bound(
        points.begin(), points.end(), minute,
        [](const TimelinePoint& point, double wanted) { return point.minute < wanted; });
    if (after == points.begin()) {
        return &points.front();
    }
    const auto before = after - 1;
    if (after == points.end() || minute - before->minute < after->minute - minute) {
        return &*before;
    }
    return &*after;
}

void drawReadout(const Plot& plot, double minute, const std::string& text, const Theme& theme) {
    constexpr float kPad = 8;
    const float x = plot.x(minute);
    DrawRectangleRec({std::round(x), plot.box.y, 1, plot.box.height}, theme.textMuted);
    const Vector2 size = measureText(text, TextStyle::Small);
    const float width = size.x + 2 * kPad;
    // Right of the line, or left of it when there is no room.
    const bool fits = x + kPad + width <= plot.box.x + plot.box.width;
    const Rectangle box{fits ? x + kPad : std::max(plot.box.x, x - kPad - width), plot.box.y + 20,
                        width, size.y + kPad};
    DrawRectangleRounded(box, 0.2f, 6, theme.control);
    drawText(text, {box.x + kPad, box.y + kPad / 2}, TextStyle::Small, theme.text);
}

}  // namespace ff
