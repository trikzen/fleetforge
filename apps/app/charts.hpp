#pragma once

#include <span>
#include <string>
#include <vector>

#include "apps/app/axis.hpp"
#include "engine/run_timeline.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The building blocks of a chart, drawn by hand with raylib. A chart is: drawAxes(), then any
// number of lines and markers in the Plot that it returns.

// Turns minutes and values into pixels.
struct Plot {
    Rectangle box{};     // between the axes
    double from = 0;     // minutes at the left edge
    double to = 1;       // and at the right edge
    double top = 1;      // the value at the upper edge; the lower edge is 0

    float x(double minute) const {
        return box.x + static_cast<float>((minute - from) / (to - from)) * box.width;
    }
    float y(double value) const {
        return box.y + box.height - static_cast<float>(value / top) * box.height;
    }
};

// "A pointer to a member": which number of a point to draw, e.g. &TimelinePoint::waitSeconds.
// So one drawLine() works for all of them.
using PointValue = double TimelinePoint::*;

enum class LineStyle { Solid, Dashed };

// The highest value in these points, for the axis. 0 if there are none.
double highestOf(std::span<const TimelinePoint> points, PointValue value);

// Only the points from this minute on.
std::span<const TimelinePoint> pointsSince(std::span<const TimelinePoint> points, double minute);

// Grid lines and labels inside `area`, for the minutes `from` to `to`.
Plot drawAxes(Rectangle area, double from, double to, const Axis& axis, const Theme& theme);

void drawLine(const Plot& plot, std::span<const TimelinePoint> points, PointValue value,
              LineStyle style, Color colour);

// Fills the space under the line.
void drawArea(const Plot& plot, std::span<const TimelinePoint> points, PointValue value,
              Color colour);

struct Bar {
    double from = 0;  // minutes
    double to = 0;
    double value = 0;
};
// Jams per minute as bars of one minute, or of more minutes together so there are never more than
// maxBars. stepMinutes: how long one point is about. A bar that is only partly there (the last one,
// usually) counts only the time it has, so it doesn't look like the jams just dropped.
std::vector<Bar> jamBars(std::span<const TimelinePoint> points, double stepMinutes, int maxBars);
void drawBars(const Plot& plot, std::span<const Bar> bars, Color colour);

// A dotted vertical line at every one of these minutes. The label goes next to it where it fits.
void drawMarkers(const Plot& plot, std::span<const double> minutes, const std::string& label,
                 Color colour);

// The point nearest to the mouse, or nullptr if the mouse isn't on the plot.
const TimelinePoint* pointUnderMouse(const Plot& plot, std::span<const TimelinePoint> points);
struct ReadoutLine {
    std::string text;
    Color colour;
};
// A thin line at `minute`, and next to it a small box with these lines of text.
void drawReadout(const Plot& plot, double minute, const std::vector<ReadoutLine>& lines,
                 const Theme& theme);

}  // namespace ff
