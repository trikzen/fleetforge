#include "apps/app/analytics_tab.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "apps/app/cards.hpp"
#include "apps/app/charts.hpp"
#include "render/renderer.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kPagePad = 16;  // round the page
constexpr float kHeaderTop = 14;
constexpr float kButtonHeight = 34;
constexpr float kTileHeight = 98;
constexpr float kChartHeight = 0.453f;  // the upper charts, as a share of the height under the tiles
constexpr float kWideChart = 0.607f;    // the widest chart, as a share of the page
constexpr int kMaxRows = 4;     // grid lines above 0
constexpr double kLowestTop = 10;  // a chart's axis goes at least this high
constexpr int kMaxBars = 30;
constexpr int kTopShelves = 5;

// Which part of the run the charts show, in minutes.
struct Window {
    double from = 0;
    double to = 0;
};

// A name, a big number with its unit, and a second line about it.
void drawTile(Rectangle box, const Theme& theme, const std::string& name, const std::string& number,
              const std::string& unit, const std::string& note) {
    drawCard(box, theme);
    const float x = box.x + kCardPadX;
    drawText(name, {x, box.y + kCardPadY}, TextStyle::Small, theme.textMuted);
    const float numberY = box.y + kCardPadY + 20;
    const Vector2 size = measureText(number, TextStyle::Title);
    drawText(number, {x, numberY}, TextStyle::Title, theme.text);
    const float unitY = numberY + size.y - measureText(unit, TextStyle::Body).y - 2;
    drawText(unit, {x + size.x + 8, unitY}, TextStyle::Body, theme.textMuted);
    drawText(shortenText(note, TextStyle::Small, box.width - 2 * kCardPadX),
             {x, box.y + box.height - kCardPadY - 16}, TextStyle::Small, theme.textMuted);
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
    constexpr int kTiles = 7;
    const float width = (row.width - (kTiles - 1) * kCardGap) / kTiles;
    const auto tile = [&](int i) {
        return Rectangle{row.x + static_cast<float>(i) * (width + kCardGap), row.y, width, row.height};
    };
    // The numbers for the last minute are the newest point of the charts, so they always agree.
    // In the first seconds of a run there is no point yet.
    const bool started = !timeline.points().empty();
    const TimelinePoint now = started ? timeline.points().back() : TimelinePoint{};
    const Counters counters = countersOf(sim);
    const std::string none = "-";

    drawTile(tile(0), theme, "Deliveries", started ? wholeNumber(now.deliveredPerMinute) : none,
             "per min", started ? "orders in: " + wholeNumber(now.ordersPerMinute) + "/min"
                                : "just started");
    const bool anyDelivered = started && !std::isnan(now.waitSeconds);
    drawTile(tile(1), theme, "Order to delivery",
             anyDelivered ? wholeNumber(now.waitSeconds) + " s" : none, "avg",
             "longest so far " + wholeNumber(timeline.longestWaitSeconds()) + " s");
    // The part of the number before it that the order was still on its shelf.
    drawTile(tile(2), theme, "Order wait time",
             anyDelivered ? wholeNumber(now.pickupWaitSeconds) + " s" : none, "avg",
             "until it is picked up");
    drawTile(tile(3), theme, "Orders per trip", anyDelivered ? oneDecimal(now.ordersPerTrip) : none,
             "avg", sim.batchingOn() ? "at most " + std::to_string(sim.ordersPerTrip())
                                     : "batching is off");
    drawTile(tile(4), theme, "Robots busy", std::to_string(counters.busy),
             "of " + std::to_string(sim.agents().size()), restOfFleet(sim));
    drawTile(tile(5), theme, "Jams", started ? std::to_string(now.jams) : none, "last min",
             std::to_string(timeline.jams()) + " in the whole run");
    drawTile(tile(6), theme, "Orders waiting", std::to_string(counters.waiting), "now",
             "most at once " + std::to_string(std::max(timeline.mostWaiting(), counters.waiting)));
}

// Names with a sample of their colour on the title's line, ending at the card's right edge.
struct LegendEntry {
    std::string name;
    Color colour;
    bool dashed = false;
};
void drawLegend(Rectangle card, const Theme& theme, const std::vector<LegendEntry>& entries) {
    float x = card.x + card.width - kCardPadX;
    const float middle = card.y + kCardPadY + 9;
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {  // from right to left
        const Vector2 size = measureText(entry->name, TextStyle::Small);
        x -= size.x;
        drawText(entry->name, {x, middle - size.y / 2}, TextStyle::Small, theme.textMuted);
        x -= 20;
        DrawRectangleRec({x, middle - 1, entry->dashed ? 5.0f : 14.0f, 2}, entry->colour);
        if (entry->dashed) {
            DrawRectangleRec({x + 9, middle - 1, 5, 2}, entry->colour);
        }
        x -= 14;
    }
}

std::string minuteText(const TimelinePoint& point) { return oneDecimal(point.minute) + " min: "; }

void drawDeliveriesChart(Rectangle box, const Theme& theme, const RunTimeline& timeline,
                         Window window) {
    const Rectangle area = drawTitledCard(box, theme, "Deliveries per minute");
    const Color line = theme.chartLines[0];
    drawLegend(box, theme, {{"Delivered", line}, {"Orders coming in", theme.textMuted, true}});

    const auto points = pointsSince(timeline.points(), window.from);
    const double highest = std::max(highestOf(points, &TimelinePoint::deliveredPerMinute),
                                    highestOf(points, &TimelinePoint::ordersPerMinute));
    const Plot plot =
        drawAxes(area, window.from, window.to, axisFor(highest, kLowestTop, kMaxRows), theme);
    drawMarkers(plot, timeline.rushHours(), "Rush hour", theme.textMuted);
    drawLine(plot, points, &TimelinePoint::ordersPerMinute, LineStyle::Dashed, theme.textMuted);
    drawLine(plot, points, &TimelinePoint::deliveredPerMinute, LineStyle::Solid, line);
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        drawReadout(plot, point->minute,
                    {{minuteText(*point) + wholeNumber(point->deliveredPerMinute) + " delivered, " +
                          wholeNumber(point->ordersPerMinute) + " in",
                      theme.text}},
                    theme);
    }
}

void drawWaitChart(Rectangle box, const Theme& theme, const RunTimeline& timeline, Window window) {
    const Rectangle area = drawTitledCard(box, theme, "Order to delivery, seconds");
    const auto points = pointsSince(timeline.points(), window.from);
    const double highest = highestOf(points, &TimelinePoint::waitSeconds);
    const Plot plot =
        drawAxes(area, window.from, window.to, axisFor(highest, kLowestTop, kMaxRows), theme);
    drawMarkers(plot, timeline.rushHours(), "Rush hour", theme.textMuted);
    drawLine(plot, points, &TimelinePoint::waitSeconds, LineStyle::Solid, theme.chartLines[0]);
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        const std::string value = std::isnan(point->waitSeconds)
                                      ? "nothing delivered"
                                      : oneDecimal(point->waitSeconds) + " s";
        drawReadout(plot, point->minute, {{minuteText(*point) + value, theme.text}}, theme);
    }
}

void drawBusyChart(Rectangle box, const Theme& theme, const RunTimeline& timeline, Window window) {
    const Rectangle area = drawTitledCard(box, theme, "Robots busy");
    drawLegend(box, theme, {{"Busy", theme.chartLines[0]}, {"Not busy", theme.chartRest}});
    const auto points = pointsSince(timeline.points(), window.from);
    const double most = highestOf(points, &TimelinePoint::robots);
    const Plot plot = drawAxes(area, window.from, window.to, axisFor(most, 2, kMaxRows), theme);
    // The whole fleet first, then the busy part over it.
    drawArea(plot, points, &TimelinePoint::robots, theme.chartRest);
    drawArea(plot, points, &TimelinePoint::busyRobots, theme.chartLines[0]);
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        drawReadout(plot, point->minute,
                    {{minuteText(*point) + oneDecimal(point->busyRobots) + " of " +
                          wholeNumber(point->robots),
                      theme.text}},
                    theme);
    }
}

void drawJamsChart(Rectangle box, const Theme& theme, const Config& config,
                   const RunTimeline& timeline, Window window) {
    const Rectangle area = drawTitledCard(box, theme, "Jams per minute");
    drawCardHint(box, theme, "waiting " + std::to_string(config.jamTicks) + "+ ticks");
    // Not the point at the very start of the window: it is about the time before it.
    constexpr double kJustAfter = 1e-6;
    const auto points = pointsSince(timeline.points(), window.from + kJustAfter);
    const std::vector<Bar> bars = jamBars(points, config.timelineStepSeconds / 60, kMaxBars);
    double highest = 0;
    for (const Bar& bar : bars) {
        highest = std::max(highest, bar.value);
    }
    const Plot plot =
        drawAxes(area, window.from, window.to, axisFor(highest, 4, kMaxRows), theme);
    drawBars(plot, bars, theme.chartLines[0]);
    if (highest == 0) {
        const std::string text = points.empty() ? "" : "No jams";
        const Vector2 size = measureText(text, TextStyle::Body);
        drawText(text, {plot.box.x + (plot.box.width - size.x) / 2,
                        plot.box.y + (plot.box.height - size.y) / 2},
                 TextStyle::Body, theme.textMuted);
        return;
    }
    if (const TimelinePoint* point = pointUnderMouse(plot, points)) {
        for (const Bar& bar : bars) {
            if (point->minute > bar.from && point->minute <= bar.to) {
                const std::string minutes = wholeNumber(bar.from) + " to " + wholeNumber(bar.to);
                drawReadout(plot, point->minute,
                            {{minutes + " min: " + oneDecimal(bar.value) + " per min", theme.text}},
                            theme);
            }
        }
    }
}

// The map with every shelf coloured by how many orders it got, and the top 5 as bars next to it.
void drawShelvesCard(Rectangle box, const Theme& theme, const Map& map, const ShelfOrders& orders) {
    constexpr float kMaxCell = 26;
    const Rectangle area = drawTitledCard(box, theme, "Shelf popularity");
    std::string hint = "orders per shelf";

    // Most orders first. The same number of orders: in the order of the map, so they don't swap
    // places all the time.
    std::vector<std::pair<GridPos, int>> top;
    for (const auto& [cell, count] : orders) {
        top.push_back({{cell.first, cell.second}, count});
    }
    std::stable_sort(top.begin(), top.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    const int most = top.empty() ? 0 : top.front().second;

    const float cell = std::floor(std::min(
        {area.height / static_cast<float>(map.height()),
         area.width * 0.6f / static_cast<float>(map.width()), kMaxCell}));
    const float gap = cell > 6 ? 1.0f : 0.0f;
    const auto cellBox = [&](int x, int y) {
        return Rectangle{area.x + static_cast<float>(x) * cell, area.y + static_cast<float>(y) * cell,
                         cell - gap, cell - gap};
    };
    const Vector2 mouse = mousePosition();
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            Color colour = theme.floor;
            if (map.at(x, y) == Cell::Shelf) {
                const auto found = orders.find({x, y});
                const int count = found == orders.end() ? 0 : found->second;
                const auto last = static_cast<int>(theme.shelfScale.size()) - 1;
                const int shade =
                    most > 0 ? static_cast<int>(std::lround(last * static_cast<double>(count) / most))
                             : 0;
                colour = theme.shelfScale[static_cast<std::size_t>(shade)];
                if (CheckCollisionPointRec(mouse, cellBox(x, y))) {
                    hint = "this shelf: " + std::to_string(count) + (count == 1 ? " order" : " orders");
                }
            } else if (map.at(x, y) != Cell::Floor) {
                colour = map.at(x, y) == Cell::DropOff ? theme.dropOff : theme.wall;
            }
            DrawRectangleRec(cellBox(x, y), colour);
        }
    }
    drawCardHint(box, theme, hint);

    // The bars, and the same numbers on the map.
    const float left = area.x + cell * static_cast<float>(map.width()) + 20;
    const float right = area.x + area.width;
    const float numberWidth = measureText(std::to_string(most), TextStyle::Small).x;
    constexpr float kRow = 24;
    for (int i = 0; i < std::min(kTopShelves, static_cast<int>(top.size())); ++i) {
        const auto& [shelf, count] = top[static_cast<std::size_t>(i)];
        const std::string rank = std::to_string(i + 1);
        const Rectangle on = cellBox(shelf.x, shelf.y);
        const Vector2 middle{on.x + on.width / 2, on.y + on.height / 2};
        const Vector2 size = measureText(rank, TextStyle::Small);
        DrawCircleV(middle, 8, theme.text);
        drawText(rank, {std::round(middle.x - size.x / 2), std::round(middle.y - size.y / 2)},
                 TextStyle::Small, theme.card);

        const float y = area.y + static_cast<float>(i) * kRow;
        drawText(rank, {left, y}, TextStyle::Small, theme.textMuted);
        const float barLeft = left + 16;
        const float full = right - numberWidth - 8 - barLeft;
        DrawRectangleRec({barLeft, y + 2, full * static_cast<float>(count) / static_cast<float>(most),
                          12},
                         theme.chartLines[0]);
        const std::string number = std::to_string(count);
        drawText(number, {right - measureText(number, TextStyle::Small).x, y}, TextStyle::Small,
                 theme.text);
    }
}

}  // namespace

AnalyticsClicks AnalyticsTab::draw(Rectangle area, const Theme& theme, const Config& config,
                                   const Simulation& sim, const RunTimeline& timeline,
                                   SavedRuns& saved, const HeadlessStatus& headless) {
    // In a low window the charts get lower, down to this; from there on the page scrolls.
    constexpr float kLowestThisRun = 540;
    const float needed = page_ == Page::ThisRun
                             ? kLowestThisRun
                             : kHeaderTop + kButtonHeight + kCardGap + comparePageHeight(saved) + kPagePad;
    DrawRectangleRec(area, theme.background);
    const float height = std::max(area.height, needed);
    const float up = scroll_.begin(area, height);
    const AnalyticsClicks clicks = drawPage({area.x, area.y - up, area.width, height}, theme, config,
                                            sim, timeline, saved, headless);
    scroll_.end(theme);
    return clicks;
}

AnalyticsClicks AnalyticsTab::drawPage(Rectangle area, const Theme& theme, const Config& config,
                                   const Simulation& sim, const RunTimeline& timeline,
                                   SavedRuns& saved, const HeadlessStatus& headless) {
    AnalyticsClicks clicks;
    widgets_.begin(theme, false);
    DrawRectangleRec(area, theme.background);

    // The row of buttons on top. The page that was open is drawn to the end of this frame.
    const Page page = page_;
    const float left = area.x + kPagePad;
    const float right = area.x + area.width - kPagePad;
    const float top = area.y + kHeaderTop;
    const std::string count = std::to_string(saved.runs().size());
    page_ = static_cast<Page>(widgets_.choice({left, top, 340, kButtonHeight},
                                              {"This run", "Compare runs (" + count + ")"},
                                              static_cast<int>(page_)));
    const float contentTop = top + kButtonHeight + kCardGap;
    const Rectangle content{left, contentTop, right - left,
                            area.y + area.height - kPagePad - contentTop};
    if (page == Page::CompareRuns) {
        constexpr float kExportWidth = 120;
        const Rectangle button{right - kExportWidth, top, kExportWidth, kButtonHeight};
        const std::size_t ticked = saved.shownIds().size();
        std::string note = headless.exported;
        float noteRight = right;
        if (ticked == 0) {
            note = "tick a run to export it";
        } else {
            clicks.exportCsv = widgets_.button(button, "Export CSV");
            noteRight = button.x - kCardGap;
            if (note.empty()) {
                note = (ticked == 1 ? "the ticked run" : "the " + std::to_string(ticked) + " ticked runs") +
                       std::string(", one row per seed");
            }
        }
        note = shortenText(note, TextStyle::Small, noteRight - (left + 340 + kCardGap));
        const Vector2 size = measureText(note, TextStyle::Small);
        drawText(note, {noteRight - size.x, top + (kButtonHeight - size.y) / 2}, TextStyle::Small,
                 theme.textMuted);
        drawComparePage(content, widgets_, saved, headless, clicks);
        return clicks;
    }

    constexpr float kSaveWidth = 100;
    constexpr float kRangeWidth = 240;
    const Rectangle save{right - kSaveWidth, top, kSaveWidth, kButtonHeight};
    if (saved.full(headless.running ? 1 : 0)) {  // the headless run needs a place when it is done
        const std::string text = "list is full";
        const Vector2 size = measureText(text, TextStyle::Small);
        drawText(text, {right - size.x, top + (kButtonHeight - size.y) / 2}, TextStyle::Small,
                 theme.textMuted);
    } else if (!timeline.points().empty()) {  // in the first seconds there is nothing to save
        clicks.saveRun = widgets_.button(save, "Save run");
    }
    const std::string recent = "Last " + wholeNumber(config.recentMinutes) + " min";
    range_ = static_cast<Range>(
        widgets_.choice({save.x - kCardGap - kRangeWidth, top, kRangeWidth, kButtonHeight},
                        {recent, "Whole run"}, static_cast<int>(range_)));
    drawThisRun(content, config, sim, timeline);
    return clicks;
}

void AnalyticsTab::drawThisRun(Rectangle area, const Config& config, const Simulation& sim,
                               const RunTimeline& timeline) {
    const Theme& theme = widgets_.theme();
    Window window;
    window.to = timeline.points().empty() ? 0 : timeline.points().back().minute;
    if (range_ == Range::Recent) {
        window.from = std::max(0.0, window.to - config.recentMinutes);
    }

    float y = area.y;
    drawTiles({area.x, y, area.width, kTileHeight}, theme, sim, timeline);
    y += kTileHeight + kCardGap;

    // Shares of the page, so the charts grow with the window.
    const float wide = std::round(area.width * kWideChart);
    const float narrow = std::round((wide - kCardGap) / 2);
    const float upper = std::round((area.y + area.height - y - kCardGap) * kChartHeight);
    const float second = area.x + wide + kCardGap;
    const float right = area.x + area.width;
    drawDeliveriesChart({area.x, y, wide, upper}, theme, timeline, window);
    drawWaitChart({second, y, right - second, upper}, theme, timeline, window);
    y += upper + kCardGap;

    const float height = area.y + area.height - y;
    drawBusyChart({area.x, y, narrow, height}, theme, timeline, window);
    drawJamsChart({area.x + narrow + kCardGap, y, wide - narrow - kCardGap, height}, theme, config,
                  timeline, window);
    drawShelvesCard({second, y, right - second, height}, theme, sim.map(),
                    range_ == Range::Recent ? timeline.recentShelfOrders() : timeline.shelfOrders());
}

}  // namespace ff
