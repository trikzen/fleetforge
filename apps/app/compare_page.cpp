// The Compare runs page of the Analytics tab: the saved runs on the left, and on the right what is
// different between the ticked ones.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "apps/app/analytics_tab.hpp"
#include "apps/app/cards.hpp"
#include "apps/app/charts.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kListWidth = 316;
constexpr float kButtonHeight = 34;
constexpr float kButtonGap = 8;
constexpr float kLine = 20;     // a line of small text
constexpr float kItem = 58;     // one saved run in the list
constexpr float kItemGap = 6;
constexpr float kRunPart = 2 * kLine + 6 + 2 * kButtonHeight + kButtonGap;  // under the list
constexpr float kTableRow = 31;
constexpr int kMaxRows = 4;
constexpr double kLowestTop = 10;

using Runs = std::vector<const SavedRun*>;

Color colourOf(const SavedRun& run, const Theme& theme) {
    return theme.chartLines[static_cast<std::size_t>(run.colour)];
}

// The robots and pathfinding of a run, under its name.
std::string detailsOf(const RunSummary& run) {
    // The number of seeds goes first, where it isn't lost if the line is cut off.
    return (run.seeds.size() > 1 ? std::to_string(run.seeds.size()) + " seeds, " : "") +
           std::to_string(run.config.robotCount) + " robots, " +
           kPathfindingNames[static_cast<std::size_t>(run.config.pathfinding)] +
           (run.changedDuringRun ? ", changed" : "");
}

void drawRunList(Rectangle box, Widgets& widgets, SavedRuns& saved) {
    const Theme& theme = widgets.theme();
    int toggled = 0;  // ids start at 1. Done after the loop: it goes through the list itself
    int removed = 0;
    float y = box.y;
    for (const SavedRun& run : saved.runs()) {
        const Rectangle item{box.x, y, box.width, kItem};
        const Rectangle cross{item.x + item.width - 28, item.y + kItem - 28, 24, 24};
        const bool shown = saved.isShown(run.id);
        const bool overCross = widgets.hovered(cross);
        if (shown || widgets.hovered(item)) {
            DrawRectangleRounded(item, 0.15f, 6, theme.control);
        }
        DrawRectangleRoundedLinesEx(item, 0.15f, 6, 1, theme.line);
        widgets.tickBox({item.x + 12, item.y + 10, 18, 18}, shown, colourOf(run, theme));

        const std::string rate = oneDecimal(run.summary.stats.deliveriesPerMinute) + "/min";
        const float rateWidth = measureText(rate, TextStyle::Body).x;
        const Color text = shown ? theme.text : theme.textMuted;
        const float left = item.x + 40;
        const float right = item.x + item.width - 10;
        drawText(rate, {right - rateWidth, item.y + 10}, TextStyle::Body, text);
        drawText(shortenText(run.name, TextStyle::Strong, right - rateWidth - 8 - left),
                 {left, item.y + 10}, TextStyle::Strong, text);
        drawText(shortenText(detailsOf(run.summary), TextStyle::Small, cross.x - left),
                 {left, item.y + 33}, TextStyle::Small, theme.textMuted);

        const Vector2 middle{cross.x + 12, cross.y + 12};
        const Color crossColour = overCross ? theme.text : theme.textMuted;
        DrawLineEx({middle.x - 4, middle.y - 4}, {middle.x + 4, middle.y + 4}, 1.5f, crossColour);
        DrawLineEx({middle.x - 4, middle.y + 4}, {middle.x + 4, middle.y - 4}, 1.5f, crossColour);
        if (widgets.clicked(cross)) {
            removed = run.id;
        } else if (widgets.clicked(item)) {
            toggled = run.id;
        }
        y += kItem + kItemGap;
    }
    if (toggled != 0) {
        saved.toggle(toggled);
    }
    if (removed != 0) {
        saved.remove(removed);
    }
}

// The Run buttons, or how far the run is, at the bottom of the list.
void drawRunButton(Rectangle box, Widgets& widgets, const SavedRuns& saved,
                   const HeadlessStatus& headless, AnalyticsClicks& clicks) {
    const Theme& theme = widgets.theme();
    const Rectangle lower{box.x, box.y + box.height - kButtonHeight, box.width, kButtonHeight};
    const Rectangle upper{box.x, lower.y - kButtonGap - kButtonHeight, box.width, kButtonHeight};
    const auto hint = [&](const std::string& first, const std::string& second) {
        drawText(shortenText(first, TextStyle::Small, box.width), {box.x, box.y}, TextStyle::Small,
                 theme.textMuted);
        drawText(shortenText(second, TextStyle::Small, box.width), {box.x, box.y + kLine},
                 TextStyle::Small, theme.textMuted);
    };
    if (headless.running) {
        const int percent = static_cast<int>(headless.progress * 100);
        const std::string which = headless.seeds > 1 ? " seed " + std::to_string(headless.seed) +
                                                           " of " + std::to_string(headless.seeds)
                                                     : "";
        drawText((headless.exporting ? "Exporting" : "Running") + which + ", " + std::to_string(percent) + "%", {box.x, box.y}, TextStyle::Small,
                 theme.textMuted);
        const Rectangle track{box.x, box.y + kLine + 4, box.width, 6};
        DrawRectangleRounded(track, 1, 6, theme.track);
        const float done = track.width * static_cast<float>(headless.progress);
        DrawRectangleRounded({track.x, track.y, std::max(done, track.height), track.height}, 1, 6,
                             theme.accent);
        clicks.stopHeadless = widgets.button(upper, "Stop");
        return;
    }
    if (saved.full()) {
        hint("The list is full.", "Remove a run with its x first.");
        return;
    }
    if (!headless.error.empty()) {
        hint("That didn't work:", headless.error);
    } else {
        hint("Runs the settings of the Simulation", // two lines of one sentence
             "tab for " + wholeNumber(headless.minutes) + " min, without drawing");
    }
    clicks.startHeadless = widgets.button(upper, "Run", true);
    clicks.startSeeds =
        widgets.button(lower, "Run " + std::to_string(headless.manySeeds) + " seeds");
}

// One chart with a line for every run, and their names at the right.
void drawRunsChart(Rectangle box, const Theme& theme, const std::string& title, const Runs& runs,
                   PointValue value, const std::string& unit) {
    constexpr float kMaxNameWidth = 130;
    constexpr float kNameLeft = 22;  // room for the dot
    Rectangle area = drawTitledCard(box, theme, title);
    double highest = 0;
    double minutes = 0;
    float nameWidth = 0;
    std::vector<std::string> names;
    for (const SavedRun* run : runs) {
        const auto& points = run->summary.points;
        highest = std::max(highest, highestOf(points, value));
        minutes = std::max(minutes, points.empty() ? 0 : points.back().minute);
        names.push_back(shortenText(run->name, TextStyle::Small, kMaxNameWidth));
        nameWidth = std::max(nameWidth, measureText(names.back(), TextStyle::Small).x);
    }
    area.width -= kNameLeft + nameWidth;
    const Plot plot = drawAxes(area, 0, minutes, axisFor(highest, kLowestTop, kMaxRows), theme);

    std::vector<float> ends;  // where each line ends, for its name
    for (const SavedRun* run : runs) {
        drawLine(plot, run->summary.points, value, LineStyle::Solid, colourOf(*run, theme));
        float end = plot.box.y + plot.box.height;
        for (const TimelinePoint& point : run->summary.points) {
            if (!std::isnan(point.*value)) {
                end = plot.y(point.*value);
            }
        }
        ends.push_back(end);
    }
    const std::vector<float> places =
        spreadOut(ends, 17, plot.box.y, plot.box.y + plot.box.height);
    const float right = plot.box.x + plot.box.width;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        DrawCircleV({right + 12, places[i]}, 4, colourOf(*runs[i], theme));
        const float height = measureText(names[i], TextStyle::Small).y;
        drawText(names[i], {right + kNameLeft, places[i] - height / 2}, TextStyle::Small, theme.text);
    }

    // The mouse picks a minute from the longest run; every run then shows its value there.
    const auto longest = std::max_element(runs.begin(), runs.end(), [](auto* a, auto* b) {
        return a->summary.points.size() < b->summary.points.size();
    });
    if (const TimelinePoint* point = pointUnderMouse(plot, (*longest)->summary.points)) {
        std::vector<ReadoutLine> lines = {{oneDecimal(point->minute) + " min", theme.textMuted}};
        const auto index = static_cast<std::size_t>(point - (*longest)->summary.points.data());
        for (std::size_t i = 0; i < runs.size(); ++i) {
            const auto& points = runs[i]->summary.points;  // the same step for every run
            const bool there = index < points.size() && !std::isnan(points[index].*value);
            lines.push_back({(there ? oneDecimal(points[index].*value) + unit : "-") + " " + names[i],
                             colourOf(*runs[i], theme)});
        }
        drawReadout(plot, point->minute, lines, theme);
    }
}

// One line of the table: a number from each run, and how to write it.
struct TableRow {
    std::string name;
    double (*number)(const SeedResult& run);  // a function pointer, as in C
    int decimals = 0;
    std::string unit;
};

std::string numberText(double value, int decimals) {
    return decimals > 0 ? oneDecimal(value) : wholeNumber(value);
}

// Is any of them the average of several seeds? Then the table says so, and shows the spread.
bool hasAverages(const Runs& runs) {
    return std::any_of(runs.begin(), runs.end(),
                       [](const SavedRun* run) { return run->summary.seeds.size() > 1; });
}

void drawTable(Rectangle box, const Theme& theme, const Runs& runs) {
    // Lambdas without a [capture] turn into plain function pointers.
    static const std::vector<TableRow> kRows = {
        {"Deliveries per min", [](const SeedResult& r) { return r.stats.deliveriesPerMinute; }, 1, ""},
        {"Order to delivery", [](const SeedResult& r) { return r.stats.meanWaitSeconds; }, 1, " s"},
        {"Order wait time", [](const SeedResult& r) { return r.stats.meanPickupWaitSeconds; }, 1, " s"},
        {"Slowest order", [](const SeedResult& r) { return r.stats.maxWaitSeconds; }, 0, " s"},
        {"Orders per trip", [](const SeedResult& r) { return r.stats.ordersPerTrip; }, 1, ""},
        {"Robots busy", [](const SeedResult& r) { return 100 * r.busyShare; }, 0, "%"},
        {"Jams per min", [](const SeedResult& r) { return r.jamsPerMinute; }, 1, ""},
    };
    const Rectangle area = drawTitledCard(box, theme, "Side by side");
    const bool averages = hasAverages(runs);
    std::string hint = averages ? "+/-: spread between the seeds (standard deviation)" : "";
    if (runs.size() > 1) {
        hint += (averages ? "   last number: " : "grey numbers: ") + std::string("difference from the baseline");
    }
    drawCardHint(box, theme, hint);
    constexpr float kDifference = 72;  // to the right of a number
    const float spreadWidth = averages ? 62 : 0;  // between them
    const float nameWidth = area.width * 0.25f;
    const float column = (area.width - nameWidth) / SavedRuns::kMaxShown;
    const auto numberRight = [&](std::size_t i) {
        return area.x + nameWidth + column * static_cast<float>(i + 1) - kDifference -
               spreadWidth;
    };
    const auto drawRight = [](const std::string& text, float right, float y, Color colour) {
        drawText(text, {right - measureText(text, TextStyle::Body).x, y}, TextStyle::Body, colour);
    };

    float y = area.y;
    drawText("Whole run", {area.x, y + 6}, TextStyle::Body, theme.textMuted);
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const bool baseline = i == 0 && runs.size() > 1;
        const std::string name =
            shortenText(runs[i]->name, TextStyle::Body, column - 40 - (baseline ? 90 : 0)) +
            (baseline ? " (baseline)" : "");
        const float right = area.x + nameWidth + column * static_cast<float>(i + 1);
        const float width = measureText(name, TextStyle::Body).x;
        drawText(name, {right - width, y + 6}, TextStyle::Body, theme.textMuted);
        DrawRectangleRec({right - width - 18, y + 10, 10, 10}, colourOf(*runs[i], theme));
    }
    const auto nextRow = [&] {
        y += kTableRow;
        DrawRectangleRec({area.x, y, area.width, 1}, theme.chartGrid);
    };
    if (averages) {
        nextRow();
        drawText("Seeds", {area.x, y + 7}, TextStyle::Body, theme.text);
        for (std::size_t i = 0; i < runs.size(); ++i) {
            const std::size_t seeds = runs[i]->summary.seeds.size();
            drawRight(seeds > 1 ? "average of " + std::to_string(seeds) : "1", numberRight(i), y + 7,
                      theme.text);
        }
    }
    for (const TableRow& row : kRows) {
        nextRow();
        drawText(row.name, {area.x, y + 7}, TextStyle::Body, theme.text);
        const double baseline = row.number(totalsOf(runs[0]->summary));
        for (std::size_t i = 0; i < runs.size(); ++i) {
            const double value = row.number(totalsOf(runs[i]->summary));
            const std::string number = numberText(value, row.decimals);
            drawRight(number + row.unit, numberRight(i), y + 7, theme.text);
            const RunSummary& run = runs[i]->summary;
            if (run.seeds.size() > 1) {
                drawText("+/-" + numberText(spreadOf(run, row.number), row.decimals),
                         {numberRight(i) + 6, y + 8}, TextStyle::Small, theme.textMuted);
            }
            if (i > 0) {
                // From the numbers as shown, so that they always add up on screen.
                const double difference =
                    std::stod(number) - std::stod(numberText(baseline, row.decimals));
                const std::string text = numberText(difference, row.decimals);
                const bool none = std::abs(difference) < 0.05;
                drawRight(none ? "same" : (difference > 0 ? "+" : "") + text,
                          numberRight(i) + spreadWidth + kDifference, y + 7, theme.textMuted);
            }
        }
    }
    nextRow();
    drawText("Froze", {area.x, y + 7}, TextStyle::Body, theme.text);
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const std::vector<SeedResult>& seeds = runs[i]->summary.seeds;
        const auto frozen = std::count_if(seeds.begin(), seeds.end(),
                                          [](const SeedResult& seed) { return seed.stats.frozen; });
        const std::string text = seeds.size() < 2 ? (frozen > 0 ? "Yes" : "No")
                                                  : std::to_string(frozen) + " of " +
                                                        std::to_string(seeds.size());
        drawRight(text, numberRight(i), y + 7, theme.text);
    }
}

// What is different between the runs, and what is the same. Returns the height it took.
float drawDifferences(Rectangle at, const Theme& theme, const Runs& runs) {
    const Comparison comparison = compareRuns(runs);
    struct Line {
        std::string label;
        std::string text;
    };
    std::vector<Line> lines;
    if (runs.size() == 1) {
        lines.push_back({"Settings: ", comparison.same});
    } else {
        lines.push_back({"Different: ", comparison.different.empty() ? "nothing, the settings are the same"
                                                                     : comparison.different});
        lines.push_back({"Same: ", comparison.same});
    }
    std::string notes;
    for (const std::string& note : comparison.notes) {
        notes += (notes.empty() ? "" : " ") + note;
    }
    if (!notes.empty()) {
        lines.push_back({"Mind: ", notes});
    }
    const float height = 2 * 10 + kLine * static_cast<float>(lines.size());
    drawCard({at.x, at.y, at.width, height}, theme);
    float y = at.y + 11;
    for (const Line& line : lines) {
        const float x = at.x + kCardPadX;
        const float labelWidth = measureText(line.label, TextStyle::Small).x;
        drawText(line.label, {x, y}, TextStyle::Small, theme.textMuted);
        drawText(shortenText(line.text, TextStyle::Small, at.width - 2 * kCardPadX - labelWidth),
                 {x + labelWidth, y}, TextStyle::Small, theme.text);
        y += kLine;
    }
    return height;
}

}  // namespace

float comparePageHeight(const SavedRuns& saved) {
    constexpr float kCard = 60;  // the list's title, and the space round it
    const float list = static_cast<float>(saved.runs().size()) * (kItem + kItemGap);
    return std::max(540.0f, kCard + list + kRunPart);
}

void drawComparePage(Rectangle area, Widgets& widgets, SavedRuns& saved,
                     const HeadlessStatus& headless, AnalyticsClicks& clicks) {
    const Theme& theme = widgets.theme();
    const float left = area.x + kListWidth + kCardGap;
    const Rectangle right{left, area.y, area.x + area.width - left, area.height};
    const Runs runs = saved.shown();  // before the list, where a click can change it
    if (runs.empty()) {
        drawCard(right, theme);
        const std::string text = saved.runs().empty()
                                     ? "Nothing to compare yet. Press Run, or Save run on the other page."
                                     : "Tick a run on the left to see it here.";
        const Vector2 size = measureText(text, TextStyle::Body);
        drawText(text, {right.x + (right.width - size.x) / 2, right.y + (right.height - size.y) / 2},
                 TextStyle::Body, theme.textMuted);
    } else {
        const float tableHeight = 2 * kCardPadY + 28 + (hasAverages(runs) ? 10 : 9) * kTableRow;
        const float top = right.y + drawDifferences(right, theme, runs) + kCardGap;
        const float tableTop = right.y + right.height - tableHeight;
        const float chartWidth = (right.width - kCardGap) / 2;
        const float chartHeight = tableTop - kCardGap - top;
        drawRunsChart({right.x, top, chartWidth, chartHeight}, theme, "Deliveries per minute", runs,
                      &TimelinePoint::deliveredPerMinute, "");
        drawRunsChart({right.x + chartWidth + kCardGap, top, chartWidth, chartHeight}, theme,
                      "Order to delivery, seconds", runs, &TimelinePoint::waitSeconds, " s");
        drawTable({right.x, tableTop, right.width, tableHeight}, theme, runs);
    }

    const Rectangle card{area.x, area.y, kListWidth, area.height};
    const Rectangle inside = drawTitledCard(card, theme, "Saved runs");
    drawCardHint(card, theme, "tick up to " + std::to_string(SavedRuns::kMaxShown));
    drawRunButton({inside.x, inside.y + inside.height - kRunPart, inside.width, kRunPart}, widgets,
                  saved, headless, clicks);
    // Last, because a click here can take a run away that the charts above were still showing.
    drawRunList({inside.x, inside.y, inside.width, inside.height - kRunPart}, widgets, saved);
}

}  // namespace ff
