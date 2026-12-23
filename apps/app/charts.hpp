#pragma once

#include <span>
#include <string>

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
    double minutes = 1;  // the right edge; the left edge is 0
    double top = 1;      // the value at the upper edge; the lower edge is 0

    float x(double minute) const {
        return box.x + static_cast<float>(minute / minutes) * box.width;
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

// Grid lines and labels inside `area`. minutes: how much time the chart shows.
Plot drawAxes(Rectangle area, double minutes, const Axis& axis, const Theme& theme);

void drawLine(const Plot& plot, std::span<const TimelinePoint> points, PointValue value,
              LineStyle style, Color colour);

// A dotted vertical line at every one of these minutes. The label goes next to it where it fits.
void drawMarkers(const Plot& plot, std::span<const double> minutes, const std::string& label,
                 Color colour);

// The point nearest to the mouse, or nullptr if the mouse isn't on the plot.
const TimelinePoint* pointUnderMouse(const Plot& plot, std::span<const TimelinePoint> points);
// A thin line at `minute` with `text` in a small box at the top.
void drawReadout(const Plot& plot, double minute, const std::string& text, const Theme& theme);

}  // namespace ff
