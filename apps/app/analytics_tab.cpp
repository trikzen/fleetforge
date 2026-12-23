#include "apps/app/analytics_tab.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "apps/app/charts.hpp"
#include "render/renderer.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kPagePad = 16;  // round the page
constexpr float kGap = 12;      // between cards
constexpr float kPadX = 14;     // inside a card
constexpr float kPadY = 12;
constexpr float kTileHeight = 98;
constexpr float kChartHeight = 282;
constexpr float kWideChart = 806;
constexpr int kMaxRows = 4;     // grid lines above 0
constexpr double kLowestTop = 10;  // a chart's axis goes at least this high

std::string whole(double value) { return std::to_string(std::lround(value)); }

std::string oneDecimal(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

void drawCard(Rectangle box, const Theme& theme) {
    constexpr float kRadius = 6;
    const float roundness = 2 * kRadius / std::min(box.width, box.height);  // raylib wants a share
    DrawRectangleRounded(box, roundness, 6, theme.card);
    DrawRectangleRoundedLinesEx(box, roundness, 6, 1, theme.line);
}

// A name, a big number with its unit, and a second line about it.
void drawTile(Rectangle box, const Theme& theme, const std::string& name, const std::string& number,
              const std::string& unit, const std::string& note) {
    drawCard(box, theme);
    const float x = box.x + kPadX;
    drawText(name, {x, box.y + kPadY}, TextStyle::Small, theme.textMuted);
    const float numberY = box.y + kPadY + 20;
    const Vector2 size = measureText(number, TextStyle::Title);
    drawText(number, {x, numberY}, TextStyle::Title, theme.text);
    const float unitY = numberY + size.y - measureText(unit, TextStyle::Body).y - 2;
    drawText(unit, {x + size.x + 8, unitY}, TextStyle::Body, theme.textMuted);
    drawText(note, {x, box.y + box.height - kPadY - 16}, TextStyle::Small, theme.textMuted);
}

// What the robots without an order are doing, e.g. "3 idle, 1 charging".
std::string restOfFleet(const Simulation& sim) {
    int idle = 0;
    int charging = 0;
    int broken = 0;
    for (const Agent& robot : sim.agents()) {
        idle += robot.state == AgentState::Idle ? 1 : 0;
        broken += robot.state == AgentState::Broken ? 1 : 0;
        charging += robot.state == AgentState::ToCharger || robot.state == AgentState::Charging;
    }
    std::string text = std::to_string(idle) + " idle";
    if (charging > 0) {
        text += ", " + std::to_string(charging) + " charging";
    }
    if (broken > 0) {
        text += ", " + std::to_string(broken) + " broken";
    }
    return text;
}

void drawTiles(Rectangle row, const Theme& theme, const Simulation& sim,
               const RunTimeline& timeline) {
    constexpr int kTiles = 5;
    const float width = (row.width - (kTiles - 1) * kGap) / kTiles;
    const auto tile = [&](int i) {
        return Rectangle{row.x + static_cast<float>(i) * (width + kGap), row.y, width, row.height};
    };
    // The numbers for the last minute are the newest point of the charts, so they always agree.
    // In the first seconds of a run there is no point yet.
    const bool started = !timeline.points().empty();
    const TimelinePoint now = started ? timeline.points().back() : TimelinePoint{};
    const Counters counters = countersOf(sim);
    const std::string none = "-";

    drawTile(tile(0), theme, "Deliveries", started ? whole(now.deliveredPerMinute) : none,
             "per min", started ? "orders come in at " + whole(now.ordersPerMinute) + " per min"
                                : "just started");
    const bool anyDelivered = started && !std::isnan(now.waitSeconds);
    drawTile(tile(1), theme, "Order to delivery",
             anyDelivered ? whole(now.waitSeconds) + " s" : none, "avg, last min",
             "longest so far " + whole(timeline.longestWaitSeconds()) + " s");
    drawTile(tile(2), theme, "Robots busy", std::to_string(counters.busy),
             "of " + std::to_string(sim.agents().size()), restOfFleet(sim));
    drawTile(tile(3), theme, "Jams", started ? std::to_string(now.jams) : none, "in the last min",
             std::to_string(timeline.jams()) + " in the whole run");
    drawTile(tile(4), theme, "Orders waiting", std::to_string(counters.waiting), "now",
             "most at once " + std::to_string(std::max(timeline.mostWaiting(), counters.waiting)));
}

// The card with the chart's title. Returns the space for the chart itself.
Rectangle chartCard(Rectangle box, const Theme& theme, const std::string& title) {
    drawCard(box, theme);
    drawText(title, {box.x + kPadX, box.y + kPadY}, TextStyle::Strong, theme.text);
    constexpr float kTitle = 28;
    return {box.x + kPadX, box.y + kPadY + kTitle, box.width - 2 * kPadX,
            box.height - 2 * kPadY - kTitle};
}

void drawDeliveriesChart(Rectangle box, const Theme& theme, const RunTimeline& timeline,
                         double minutes) {
    const Rectangle area = chartCard(box, theme, "Deliveries per minute");
    // The legend, from right to left.
    float x = box.x + box.width - kPadX;
    const float middle = box.y + kPadY + 9;
    const auto legend = [&](const std::string& name, Color colour, bool dashed) {
        const Vector2 size = measureText(name, TextStyle::Small);
        x -= size.x;
        drawText(name, {x, middle - size.y / 2}, TextStyle::Small, theme.textMuted);
        x -= 20;
        DrawRectangleRec({x, middle - 1, dashed ? 5.0f : 14.0f, 2}, colour);
        if (dashed) {
            DrawRectangleRec({x + 9, middle - 1, 5, 2}, colour);
        }
        x -= 14;
    };
    legend("Orders coming in", theme.textMuted, true);
    legend("Delivered", theme.chartLine, false);

    const auto& points = timeline.points();
    const double highest = std::max(highestOf(points, &TimelinePoint::deliveredPerMinute),
                                    highestOf(points, &TimelinePoint::ordersPerMinute));
    const Plot plot = drawAxes(area, minutes, axisFor(highest, kLowestTop, kMaxRows), theme);
    drawMarkers(plot, timeline.rushHours(), "Rush hour", theme.textMuted);
    drawLine(plot, points, &TimelinePoint::ordersPerMinute, LineStyle::Dashed, theme.textMuted);
    drawLine(plot, points, &TimelinePoint::deliveredPerMinute, LineStyle::Solid, theme.chartLine);
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        drawReadout(plot, point->minute,
                    oneDecimal(point->minute) + " min: " + whole(point->deliveredPerMinute) +
                        " delivered, " + whole(point->ordersPerMinute) + " in",
                    theme);
    }
}

void drawWaitChart(Rectangle box, const Theme& theme, const RunTimeline& timeline,
                   double minutes) {
    const Rectangle area = chartCard(box, theme, "Order to delivery, seconds");
    const auto& points = timeline.points();
    const double highest = highestOf(points, &TimelinePoint::waitSeconds);
    const Plot plot = drawAxes(area, minutes, axisFor(highest, kLowestTop, kMaxRows), theme);
    drawMarkers(plot, timeline.rushHours(), "Rush hour", theme.textMuted);
    drawLine(plot, points, &TimelinePoint::waitSeconds, LineStyle::Solid, theme.chartLine);
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        const std::string value = std::isnan(point->waitSeconds)
                                      ? "nothing delivered"
                                      : oneDecimal(point->waitSeconds) + " s";
        drawReadout(plot, point->minute, oneDecimal(point->minute) + " min: " + value, theme);
    }
}

}  // namespace

void drawAnalyticsTab(Rectangle area, const Theme& theme, const Simulation& sim,
                      const RunTimeline& timeline) {
    DrawRectangleRec(area, theme.background);
    const float left = area.x + kPagePad;
    const float width = area.width - 2 * kPagePad;

    float y = area.y + kPagePad;
    drawTiles({left, y, width, kTileHeight}, theme, sim, timeline);
    y += kTileHeight + kGap;

    const auto& points = timeline.points();
    const double minutes = points.empty() ? 0 : points.back().minute;
    drawDeliveriesChart({left, y, kWideChart, kChartHeight}, theme, timeline, minutes);
    drawWaitChart({left + kWideChart + kGap, y, width - kWideChart - kGap, kChartHeight}, theme,
                  timeline, minutes);
}

}  // namespace ff
