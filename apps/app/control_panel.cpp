#include "apps/app/control_panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "apps/app/saved_runs.hpp"
#include "render/logo.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kTopBarPad = 20;
constexpr float kButtonHeight = 34;
constexpr float kPanelPad = 16;    // round the two columns of cards
constexpr float kCardGap = 12;     // between cards, and between the columns
constexpr float kCardPad = 16;     // inside a card
constexpr float kRowGap = 12;      // between the rows of a card
constexpr float kLabelGap = 8;     // between a label and its control
constexpr float kIndent = 12;      // sub-settings, under the switch they belong to
constexpr float kSpeedSlider = 100;    // at 1360 wide; in a wider window it is longer
constexpr float kMinSpeedSlider = 50;
constexpr float kMaxSpeedSlider = 220;
constexpr float kRoomForWords = 160;   // Pause and Reset get their words in a window this much wider
constexpr float kIconButton = 44;

// In the order of the Tab enum.
const std::vector<std::string> kTabNames = {"Simulation", "Analytics", "Map editor"};

// Ids that tell the sliders apart while one is dragged.
enum SliderId { kSpeed, kRobots, kOrderRate, kSkew, kOften, kRepair, kSlowSteps };

// And the number boxes, while one is typed in.
enum NumberBoxId { kSeedBox };

// Two columns fill Config::panelWidth; a third one is as wide as those.
float columnWidthOf(const Config& config) {
    return (static_cast<float>(config.panelWidth) - 2 * kPanelPad - kCardGap) / 2;
}

constexpr float kRandomButton = 104;  // width of the seed's Random button

// Draws text with its middle at `middle`, starting at x.
void drawMiddle(const std::string& text, float x, float middle, TextStyle style, Color colour) {
    drawText(text, {x, middle - measureText(text, style).y / 2}, style, colour);
}

std::string oneDecimal(double value) {
    char text[16];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

}  // namespace

// The inside of one card, from top to bottom. Each row reserves its height and draws itself.
//
// A card's background has to be drawn before what is in it, but its height is only known after.
// So every card is laid out twice: first `measuring`, where rows only add up their heights and
// change nothing, then for real on top of the background. See ControlPanel::draw().
class Card {
public:
    Card(Widgets& widgets, Rectangle area, bool measuring)
        : w_(widgets), x_(area.x + kCardPad), y_(area.y + kCardPad),
          width_(area.width - 2 * kCardPad), measuring_(measuring) {}

    float height(float top) const { return y_ - top - kRowGap + kCardPad; }

    void title(const std::string& text) {
        if (!measuring_) {
            drawText(text, {x_, y_}, TextStyle::Small, w_.theme().textMuted);
        }
        y_ += 18 + kRowGap;
    }

    // A label with its value on the right, and a slider under it.
    double slider(const std::string& label, const std::string& value, int id, double current,
                  double min, double max) {
        labelRow(label, value, "");
        const Rectangle box{x_, y_, width_, 18};
        y_ += 18 + kRowGap;
        return measuring_ ? current : w_.slider(id, box, current, min, max);
    }

    // A label with its key on the right, and a row of choices under it.
    int choice(const std::string& label, const std::string& key,
               const std::vector<std::string>& names, int current) {
        labelRow(label, "", key);
        const Rectangle box{x_, y_, width_, kButtonHeight};
        y_ += kButtonHeight + kRowGap;
        return measuring_ ? current : w_.choice(box, names, current);
    }

    // A label, its key, and an on/off switch on the right.
    bool toggle(const std::string& label, const std::string& key, bool on) {
        constexpr float kHeight = 26;
        constexpr float kSwitchWidth = 44;
        const Rectangle box{x_ + width_ - kSwitchWidth, y_ + 2, kSwitchWidth, kHeight - 4};
        if (!measuring_) {
            drawMiddle(label, x_, y_ + kHeight / 2, TextStyle::Body, w_.theme().text);
            if (!key.empty()) {
                w_.keyBadge({box.x - 10, y_ + 2}, key);
            }
            on = w_.toggle(box, on);
        }
        y_ += kHeight + kRowGap;
        return on;
    }

    // A setting that belongs to the switch above it: indented, with a line on its left, and
    // dimmed while that switch is off (it can still be changed then).
    double subSlider(const std::string& label, const std::string& value, int id, double current,
                     double min, double max, bool parentOn) {
        constexpr float kHeight = 24;
        constexpr float kLabelWidth = 72;
        constexpr float kValueWidth = 60;
        const float left = x_ + kIndent;
        const Rectangle box{left + kLabelWidth, y_ + 2,
                            width_ - kIndent - kLabelWidth - kValueWidth, kHeight - 4};
        if (!measuring_) {
            const Theme& t = w_.theme();
            DrawRectangleRec({x_ + 2, y_ - 4, 2, kHeight + 8}, t.line);
            const Color colour = parentOn ? t.textMuted : Fade(t.textMuted, 0.5f);
            drawMiddle(label, left, y_ + kHeight / 2, TextStyle::Body, colour);
            const Vector2 size = measureText(value, TextStyle::Strong);
            drawMiddle(value, x_ + width_ - size.x, y_ + kHeight / 2, TextStyle::Strong,
                       parentOn ? t.text : colour);
            current = w_.slider(id, box, current, min, max);
        }
        y_ += kHeight + kRowGap;
        return current;
    }

    // The same with a few choices instead of a slider.
    int subChoice(const std::string& label, const std::string& key,
                  const std::vector<std::string>& names, int current, bool parentOn) {
        if (!measuring_) {
            DrawRectangleRec({x_ + 2, y_ - 2, 2, kButtonHeight + 4}, w_.theme().line);
        }
        return choiceRow(label, key, names, current, kIndent, parentOn);
    }

    // A label, a few short choices and their key on one line, which takes less height than choice().
    int inlineChoice(const std::string& label, const std::string& key,
                     const std::vector<std::string>& names, int current) {
        return choiceRow(label, key, names, current, 0, true);
    }

    // A full-width button, with a small drawing before its text if `icon` is given.
    bool button(const std::string& text, void (*icon)(Vector2 at, Color colour) = nullptr) {
        const Rectangle box{x_, y_, width_, kButtonHeight};
        y_ += kButtonHeight + kRowGap;
        if (measuring_) {
            return false;
        }
        const std::string shown = icon ? "   " + text : text;  // room for the icon
        const bool pressed = w_.button(box, shown);
        if (icon) {
            const float textWidth = measureText(shown, TextStyle::Body).x;
            icon({box.x + (box.width - textWidth) / 2 + 7, box.y + box.height / 2},
                 w_.theme().text);
        }
        return pressed;
    }

    void hint(const std::string& text) {
        if (!measuring_) {
            drawText(text, {x_, y_ - kRowGap / 2}, TextStyle::Small, w_.theme().textMuted);
        }
        y_ += 16 + kRowGap / 2;
    }

    // A full-width box for a control drawn elsewhere (the map picker).
    Rectangle reserve(float height) {
        const Rectangle box{x_, y_, width_, height};
        y_ += height + kRowGap;
        return box;
    }

private:
    int choiceRow(const std::string& label, const std::string& key,
                  const std::vector<std::string>& names, int current, float indent, bool enabled) {
        constexpr float kLabelsEnd = 72;  // the same for every row, so the choices line up
        constexpr float kKeyWidth = 34;
        const Rectangle box{x_ + kLabelsEnd, y_, width_ - kLabelsEnd - kKeyWidth, kButtonHeight};
        if (!measuring_) {
            const Theme& t = w_.theme();
            const Color colour = indent > 0 ? t.textMuted : t.text;
            drawMiddle(label, x_ + indent, y_ + kButtonHeight / 2, TextStyle::Body,
                       enabled ? colour : Fade(colour, 0.5f));
            current = w_.choice(box, names, current);
            if (!enabled) {
                DrawRectangleRec(box, Fade(t.card, 0.5f));
            }
            w_.keyBadge({x_ + width_, y_ + (kButtonHeight - 22) / 2}, key);
        }
        y_ += kButtonHeight + kRowGap;
        return current;
    }

    void labelRow(const std::string& label, const std::string& value, const std::string& key) {
        if (!measuring_) {
            const Theme& t = w_.theme();
            drawText(label, {x_, y_}, TextStyle::Body, t.text);
            if (!value.empty()) {
                const Vector2 size = measureText(value, TextStyle::Strong);
                drawText(value, {x_ + width_ - size.x, y_}, TextStyle::Strong, t.text);
            }
            if (!key.empty()) {
                w_.keyBadge({x_ + width_, y_ - 2}, key);
            }
        }
        y_ += 22 + kLabelGap;
    }

    Widgets& w_;
    float x_;
    float y_;
    float width_;
    bool measuring_;
};

namespace {

void pauseIcon(Vector2 at, Color colour) {
    DrawRectangleRec({at.x - 5, at.y - 6, 4, 12}, colour);
    DrawRectangleRec({at.x + 1, at.y - 6, 4, 12}, colour);
}

// A circular arrow: three quarters of a ring, with an arrowhead where it ends.
void resetIcon(Vector2 at, Color colour) {
    DrawRing(at, 4.5f, 6.5f, -45, 225, 24, colour);
    DrawTriangle({at.x + 2, at.y - 9}, {at.x + 2, at.y - 1}, {at.x + 8, at.y - 5}, colour);
}

// The four corners of a screen.
void fullScreenIcon(Vector2 at, Color colour) {
    constexpr float kHalf = 7;
    constexpr float kArm = 5;
    for (const float x : {-1.0f, 1.0f}) {
        for (const float y : {-1.0f, 1.0f}) {
            const Vector2 corner{at.x + x * kHalf, at.y + y * kHalf};
            DrawRectangleRec({std::min(corner.x, corner.x - x * kArm), corner.y - (y > 0 ? 2.0f : 0.0f),
                              kArm, 2}, colour);
            DrawRectangleRec({corner.x - (x > 0 ? 2.0f : 0.0f), std::min(corner.y, corner.y - y * kArm),
                              2, kArm}, colour);
        }
    }
}

void playIcon(Vector2 at, Color colour) {
    DrawTriangle({at.x - 4, at.y - 6}, {at.x - 4, at.y + 6}, {at.x + 6, at.y}, colour);
}

void boltIcon(Vector2 at, Color colour) {
    drawBolt(at, 22, colour);
}

void targetIcon(Vector2 at, Color colour) {
    DrawRing(at, 4.5f, 6.5f, 0, 360, 24, colour);
    DrawCircleV(at, 2, colour);
}

// Three rising bars, for the stress test.
void barsIcon(Vector2 at, Color colour) {
    for (int i = 0; i < 3; ++i) {
        const float height = 5.0f + 3.5f * static_cast<float>(i);
        DrawRectangleRec({at.x - 7 + 5.0f * static_cast<float>(i), at.y + 6 - height, 3.5f, height},
                         colour);
    }
}

// What the stress test is doing, in one short line.
std::string stressStatus(const StressTest& stress, int robots, int maxRobots) {
    switch (stress.phase) {
        case StressTest::Phase::Off:
            return "adds robots until it peaks";
        case StressTest::Phase::WarmingUp:
        case StressTest::Phase::Measuring:
            return "round " + std::to_string(stress.rounds + 1) + ": " + std::to_string(robots) +
                   " robots, best " + oneDecimal(stress.bestRate) + "/min";
        case StressTest::Phase::Done:
            // Stopped by the limit, not by a peak: more robots might still help.
            return (stress.bestRobots >= maxRobots ? "still rising at " : "peak: ") +
                   std::to_string(stress.bestRobots) + " robots, " + oneDecimal(stress.bestRate) +
                   "/min";
    }
    return "";
}

}  // namespace

ControlPanel::ControlPanel(const Config& config) : config_(config) {}

PanelClicks ControlPanel::draw(Rectangle topBar, Rectangle area, const Theme& theme,
                               Settings& settings, const Counters& counters,
                               const StressTest& stress, bool helpOpen, int columns) {
    PanelClicks clicks;
    // While the map list is open it lies over other controls, so those must ignore the mouse.
    widgets_.begin(theme, mapListOpen_);

    // Remembered first: a click on a tab changes settings.tab, but this frame finishes the page
    // it started. The new one is drawn from the next frame on.
    const Tab tab = settings.tab;
    drawTopBar(topBar, settings, counters, helpOpen, clicks);
    if (tab != Tab::Simulation) {
        return clicks;  // the other page fills the space under the bar itself
    }
    DrawRectangleRec(area, theme.panel);
    DrawRectangleRec({area.x, area.y, 1, area.height}, theme.line);

    const std::vector<PanelCard> all = cards(settings, clicks, stress);
    const float up = scroll_.begin(area, size(columns, settings, stress).height);
    const float count = static_cast<float>(columns);
    const float columnWidth = (area.width - 2 * kPanelPad - (count - 1) * kCardGap) / count;
    std::vector<float> ends(static_cast<std::size_t>(columns), area.y + kPanelPad - up);
    for (const PanelCard& card : all) {
        const int column = card.columnOf(columns);
        float& y = ends[static_cast<std::size_t>(column)];  // where this column's next card starts
        const float x = area.x + kPanelPad + static_cast<float>(column) * (columnWidth + kCardGap);
        // The background first, then what is in it.
        Card measure(widgets_, {x, y, columnWidth, 0}, true);
        card.contents(measure);
        const Rectangle box{x, y, columnWidth, measure.height(y)};
        DrawRectangleRounded(box, 0.04f, 6, theme.card);
        DrawRectangleRoundedLinesEx(box, 0.04f, 6, 1, theme.line);
        Card real(widgets_, box, false);
        card.contents(real);
        y += box.height + kCardGap;
    }
    drawSeedRow(settings);
    drawMapList(settings, area);  // last, so when it is open it covers what is below it
    scroll_.end(theme);
    return clicks;
}

PanelSize ControlPanel::size(int columns, const Settings& settings, const StressTest& stress) {
    Settings unchanged = settings;  // measuring changes nothing, but the cards want to be able to
    PanelClicks none;
    std::vector<float> heights(static_cast<std::size_t>(columns), 0.0f);
    for (const PanelCard& card : cards(unchanged, none, stress)) {
        Card measure(widgets_, {0, 0, columnWidthOf(config_), 0}, true);
        card.contents(measure);
        const int column = card.columnOf(columns);
        heights[static_cast<std::size_t>(column)] += measure.height(0) + kCardGap;
    }
    const float count = static_cast<float>(columns);
    return {count * columnWidthOf(config_) + (count - 1) * kCardGap + 2 * kPanelPad,
            *std::max_element(heights.begin(), heights.end()) - kCardGap + 2 * kPanelPad};
}

// [&]: each lambda can use (and change) what is given to this function, like settings and
// clicks, by reference, and the panel's own members. They only live as long as the frame.
std::vector<ControlPanel::PanelCard> ControlPanel::cards(Settings& settings, PanelClicks& clicks,
                                                         const StressTest& stress) {
    std::vector<PanelCard> all;
    // The numbers: which column it is in, of two and of three.
    all.push_back({0, 0, [&](Card& c) {
        c.title("FLEET");
        const double robots = c.slider("Robots", std::to_string(settings.robotCount), kRobots,
                                       settings.robotCount, 1, config_.maxRobots);
        settings.robotCount = static_cast<int>(std::lround(robots));
        settings.strategy = static_cast<StrategyKind>(c.choice(
            "Strategy", "S", kStrategyNames, static_cast<int>(settings.strategy)));
        settings.pathfinding = static_cast<PathfindingKind>(c.choice(
            "Pathfinding", "P", kPathfindingNames, static_cast<int>(settings.pathfinding)));
        settings.forecasting = c.toggle("Forecasting", "F", settings.forecasting);
    }});
    all.push_back({0, 1, [&](Card& c) {
        c.title("ORDERS");
        // Sliders give fractions, so each one is rounded: to whole robots, to steps of the
        // order rate, to tenths of the skew.
        const double rate = c.slider("Orders per minute",
                                     std::to_string(std::lround(settings.ordersPerMinute)),
                                     kOrderRate, settings.ordersPerMinute, 0,
                                     config_.maxOrdersPerMinute);
        settings.ordersPerMinute = std::round(rate / config_.orderRateStep) * config_.orderRateStep;
        settings.popularShelves = c.toggle("Popular shelves", "H", settings.popularShelves);
        const double skew = c.subSlider("Skew", oneDecimal(settings.shelfSkew), kSkew,
                                        settings.shelfSkew, 0, config_.maxShelfSkew,
                                        settings.popularShelves);
        settings.shelfSkew = std::round(skew / config_.shelfSkewStep) * config_.shelfSkewStep;
        clicks.rushHour =
            c.button("Rush hour: +" + std::to_string(config_.rushHourOrders) + " orders", boltIcon);
    }});
    all.push_back({0, 0, [&](Card& c) {
        c.title("MAP AND SEED");
        mapBox_ = c.reserve(kButtonHeight);
        seedRow_ = c.reserve(kButtonHeight);
    }});
    all.push_back({1, 2, [&](Card& c) {
        c.title("THINGS THAT GO WRONG");
        settings.battery = c.toggle("Battery", "B", settings.battery);
        settings.variableTravel = c.toggle("Variable travel times", "V", settings.variableTravel);
        const double slow =
            c.subSlider("Slow", std::to_string(settings.slowStepPercent) + "%", kSlowSteps,
                        settings.slowStepPercent, 0, config_.maxSlowStepPercent,
                        settings.variableTravel);
        settings.slowStepPercent =
            static_cast<int>(std::lround(slow / config_.slowStepPercentStep)) *
            config_.slowStepPercentStep;
        settings.breakdowns = c.toggle("Breakdowns", "K", settings.breakdowns);
        const double often =
            c.subSlider("Often", std::to_string(settings.breakdownsPerHour) + "/h", kOften,
                        settings.breakdownsPerHour, 1, config_.maxBreakdownsPerHour,
                        settings.breakdowns);
        settings.breakdownsPerHour = static_cast<int>(std::lround(often));
        // Not under the switch: robots you break yourself take as long to repair.
        const double repair = c.slider("Repair time", std::to_string(settings.repairSeconds) + " s",
                                       kRepair, settings.repairSeconds, config_.repairSecondsStep,
                                       config_.maxRepairSeconds);
        settings.repairSeconds = static_cast<int>(std::lround(repair / config_.repairSecondsStep)) *
                                 config_.repairSecondsStep;
        clicks.breakRobot = c.button("Break a robot", targetIcon);
        c.hint("or click a robot to break it");
        c.hint("click it again to fix it now");
    }});
    all.push_back({1, 1, [&](Card& c) {
        c.title("APPEARANCE");
        settings.realistic = c.toggle("Realistic", "L", settings.realistic);
        settings.shift = static_cast<Shift>(c.subChoice("Shift", "N", {"Day", "Night"},
                                                        static_cast<int>(settings.shift),
                                                        settings.realistic));
        std::vector<std::string> themeNames;
        for (const ThemeKind kind : kAllThemes) {
            themeNames.push_back(themeFor(kind).name);
        }
        settings.theme = static_cast<ThemeKind>(
            c.inlineChoice("Theme", "T", themeNames, static_cast<int>(settings.theme)));
        settings.batteryBars = static_cast<BatteryBars>(c.choice(
            "Battery bars", "", {"Off", "Low", "All"}, static_cast<int>(settings.batteryBars)));
    }});
    all.push_back({1, 2, [&](Card& c) {
        c.title("EXPERIMENTS");
        clicks.stressTest = c.button(stress.running() ? "Stop stress test" : "Stress test", barsIcon);
        c.hint(stressStatus(stress, settings.robotCount, config_.stressMaxRobots));
    }});
    return all;
}

void ControlPanel::drawTopBar(Rectangle area, Settings& settings, const Counters& counters,
                              bool helpOpen, PanelClicks& clicks) {
    const Theme& t = widgets_.theme();
    DrawRectangleRec(area, t.topBar);
    DrawRectangleRec({area.x, area.y + area.height - 1, area.width, 1}, t.line);
    const float middle = area.y + area.height / 2;
    const float top = middle - kButtonHeight / 2;
    float x = area.x + kTopBarPad;
    // In a wider window, part of the extra width goes between the groups, and into the slider.
    const float extra = area.width - static_cast<float>(config_.windowWidth);
    const float spread = std::clamp(extra / 12, 0.0f, 24.0f);
    const float sliderWidth = std::clamp(kSpeedSlider + extra / 4, kMinSpeedSlider, kMaxSpeedSlider);

    // The name is the way back to the welcome screen. As high as the bar, so it is easy to hit.
    const Vector2 logo = measureLogo(TextStyle::Logo);
    drawLogo({x, middle - logo.y / 2}, TextStyle::Logo, t);
    const Rectangle home{x, area.y, logo.x, area.height};
    clicks.overHome = widgets_.hovered(home);
    clicks.home = widgets_.clicked(home);
    x += logo.x + 16 + spread;

    const Tab openTab = settings.tab;  // a click below changes settings.tab; see draw()
    for (std::size_t i = 0; i < kTabNames.size(); ++i) {
        const Tab tab = static_cast<Tab>(i);
        const Rectangle box{x, area.y, measureText(kTabNames[i], TextStyle::Body).x + 28,
                            area.height};
        if (widgets_.tab(box, kTabNames[i], tab == openTab)) {
            settings.tab = tab;
        }
        x += box.width;
    }
    x += 16 + spread;

    const Rectangle fullScreen{area.x + area.width - kTopBarPad - kButtonHeight, top, kButtonHeight,
                               kButtonHeight};
    clicks.fullScreen = widgets_.button(fullScreen, "");
    fullScreenIcon({fullScreen.x + kButtonHeight / 2, middle}, t.text);
    helpButton_ = {fullScreen.x - 8 - kButtonHeight, top, kButtonHeight, kButtonHeight};
    clicks.help = widgets_.button(helpButton_, "?", helpOpen);
    const float right = helpButton_.x - 14;
    freeBar_ = {x, area.y, right - x, area.height};
    if (openTab == Tab::MapEditor) {
        return;
    }

    // Without room for the words, only the icons: three tabs and the counters fill a narrow bar.
    const bool words = extra >= kRoomForWords;
    const Rectangle pause{x, top, words ? 100 : kIconButton, kButtonHeight};
    if (widgets_.button(pause, !words ? "" : settings.paused ? "   Play" : "   Pause")) {
        settings.paused = !settings.paused;
    }
    (settings.paused ? playIcon : pauseIcon)({pause.x + (words ? 24 : kIconButton / 2), middle},
                                             t.text);
    x += pause.width + 8;

    // Next to pause: start the run again from tick 0 with the default settings (R).
    const Rectangle reset{x, top, words ? 92 : kIconButton, kButtonHeight};
    clicks.reset = widgets_.button(reset, words ? "   Reset" : "");
    resetIcon({reset.x + (words ? 20 : kIconButton / 2), middle}, t.text);
    x += reset.width + 20 + spread;

    // The slider covers 1x to maxSliderSpeed; the Max button next to it is the special speed.
    // At max the knob sits at the right end, and moving it gives a normal speed again.
    const bool atMax = settings.speed == Config::kMaxSpeed;
    const double speed =
        widgets_.slider(kSpeed, {x, middle - 9, sliderWidth, 18},
                        atMax ? config_.maxSliderSpeed : settings.speed, 1, config_.maxSliderSpeed);
    const int step = static_cast<int>(std::lround(speed));
    if (!atMax || step != config_.maxSliderSpeed) {
        settings.speed = step;
    }
    x += sliderWidth + 14;
    const std::string speedText = atMax ? "Max" : std::to_string(settings.speed) + "x";
    drawMiddle(speedText, x, middle, TextStyle::Strong, t.text);
    x += 44;
    if (widgets_.button({x, top, 56, kButtonHeight}, "Max", atMax)) {
        settings.speed = atMax ? config_.maxSliderSpeed : Config::kMaxSpeed;
    }
    x += 56 + 14;

    if (openTab == Tab::Simulation) {
        drawCounters(area, x, right, counters);
    } else {
        drawRunSetup(area, x, right, settings);
    }
}

// Live counters, each in a rounded box: the name in grey, the number in bold. They end at `right`,
// so longer numbers grow into the empty part of the bar and not off its end. When that is full, in
// a narrow window, the boxes get tighter, and if that isn't enough the last ones are left out.
void ControlPanel::drawCounters(Rectangle area, float leftEnd, float right,
                                const Counters& counters) {
    const Theme& t = widgets_.theme();
    const float middle = area.y + area.height / 2;
    const float top = middle - kButtonHeight / 2;
    const std::pair<const char*, std::string> shown[] = {
        {"Delivered", std::to_string(counters.delivered)},
        {"Waiting", std::to_string(counters.waiting)},
        {"Busy", std::to_string(counters.busy)},
        {"Tick", std::to_string(counters.tick)},
    };
    float gap = 6;       // between the boxes
    float pad = 12;      // inside a box, left and right
    float nameGap = 10;  // between the name and the number
    const auto widthOf = [&](const auto& counter) {
        return measureText(counter.first, TextStyle::Body).x + nameGap +
               measureText(counter.second, TextStyle::Strong).x + 2 * pad;
    };
    std::size_t count = std::size(shown);
    const auto leftOf = [&] {  // where the row starts, if it ends at `right`
        float x = right + gap;
        for (std::size_t i = 0; i < count; ++i) {
            x -= widthOf(shown[i]) + gap;
        }
        return std::round(x);
    };
    if (leftOf() < leftEnd) {
        gap = 4;
        pad = 8;
        nameGap = 6;
    }
    while (count > 0 && leftOf() < leftEnd) {
        --count;
    }
    float x = leftOf();
    for (std::size_t i = 0; i < count; ++i) {
        const auto& [name, value] = shown[i];  // structured binding: the pair's two halves
        const float nameWidth = measureText(name, TextStyle::Body).x;
        const float width = widthOf(shown[i]);
        DrawRectangleRounded({x, top, width, kButtonHeight}, 1.0f, 8, t.control);
        drawMiddle(name, x + pad, middle, TextStyle::Body, t.textMuted);
        drawMiddle(value, x + pad + nameWidth + nameGap, middle, TextStyle::Strong, t.text);
        x += width + gap;
    }
}

// What is running, between `leftEnd` and `right` and ending there: map, robots, strategy,
// pathfinding and seed, with dots between them. The cards that show this are on the other tab.
void ControlPanel::drawRunSetup(Rectangle area, float leftEnd, float right,
                                const Settings& settings) {
    const Theme& t = widgets_.theme();
    const float middle = area.y + area.height / 2;
    std::string parts[] = {
        config_.maps[static_cast<std::size_t>(settings.mapIndex)].name,
        std::to_string(settings.robotCount) + (settings.robotCount == 1 ? " robot" : " robots"),
        kStrategyNames[static_cast<std::size_t>(settings.strategy)],
        kPathfindingNames[static_cast<std::size_t>(settings.pathfinding)],
        "seed " + std::to_string(settings.seed),
    };
    constexpr float kDotGap = 20;  // from one part to the next, with the dot halfway
    // The map's name comes first and can be long, so that one is cut off if they don't all fit.
    float room = right - leftEnd;
    for (std::size_t i = 1; i < std::size(parts); ++i) {
        room -= measureText(parts[i], TextStyle::Small).x + kDotGap;
    }
    parts[0] = shortenText(parts[0], TextStyle::Small, room);
    // From right to left, because the right end is what is fixed. std::rbegin and std::rend
    // walk an array backwards.
    for (auto part = std::rbegin(parts); part != std::rend(parts); ++part) {
        const float left = right - measureText(*part, TextStyle::Small).x;
        drawMiddle(*part, left, middle, TextStyle::Small, t.textMuted);
        right = left - kDotGap;
        if (std::next(part) != std::rend(parts)) {
            // A square: a circle this small comes out as a triangle.
            DrawRectangleRec({std::round(left - kDotGap / 2) - 1, middle - 1, 3, 3}, t.textMuted);
        }
    }
}

// The seed box and the Random button next to it. Both only change settings.seed; the app then
// starts a fresh run on it, as it does for a new map.
void ControlPanel::drawSeedRow(Settings& settings) {
    const Rectangle box{seedRow_.x, seedRow_.y, seedRow_.width - kRandomButton - kLabelGap,
                        seedRow_.height};
    const Rectangle random{box.x + box.width + kLabelGap, seedRow_.y, kRandomButton,
                           seedRow_.height};
    // While you type, the box shows what you typed; otherwise the seed that is running.
    if (!widgets_.typing()) {
        seedText_ = std::to_string(settings.seed);
    }
    if (widgets_.numberBox(kSeedBox, box, "Seed", seedText_, config_.maxSeedDigits) &&
        !seedText_.empty()) {  // an empty box keeps the old seed
        // stoul: string to unsigned long. Nine digits always fit, so it can't overflow.
        settings.seed = static_cast<std::uint32_t>(std::stoul(seedText_));
    }
    if (widgets_.button(random, "Random")) {
        // raylib's own random numbers, not the simulation's: picking a seed must not use up
        // numbers of the run it replaces. A new seed, never the same one again.
        const std::uint32_t old = settings.seed;
        while (settings.seed == old) {
            settings.seed = static_cast<std::uint32_t>(
                GetRandomValue(1, static_cast<int>(config_.maxRandomSeed)));
        }
    }
}

// The map picker: a box with the map's name, and when it is open, the list of maps under or over it.
void ControlPanel::drawMapList(Settings& settings, Rectangle area) {
    const Theme& t = widgets_.theme();
    const Vector2 mouse = mousePosition();
    const bool clickedNow = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool overBox = CheckCollisionPointRec(mouse, mapBox_);

    DrawRectangleRounded(mapBox_, 0.2f, 6, overBox || mapListOpen_ ? t.controlHover : t.control);
    const std::string current = config_.maps[static_cast<std::size_t>(settings.mapIndex)].name;
    drawMiddle(current, mapBox_.x + 12, mapBox_.y + mapBox_.height / 2, TextStyle::Body, t.text);
    const float cx = mapBox_.x + mapBox_.width - 18;
    const float cy = mapBox_.y + mapBox_.height / 2;
    DrawTriangle({cx - 6, cy - 3}, {cx, cy + 4}, {cx + 6, cy - 3}, t.text);  // the little arrow

    if (!mapListOpen_) {
        if (clickedNow && overBox) {
            mapListOpen_ = true;
        }
        return;
    }
    const float rowHeight = kButtonHeight;
    const float height = rowHeight * static_cast<float>(config_.maps.size());
    const float below = mapBox_.y + mapBox_.height + 4;
    // With maps added while the app runs it can get too long to go down from here: then it goes up.
    const Rectangle list{mapBox_.x, below + height <= area.y + area.height ? below : mapBox_.y - 4 - height,
                         mapBox_.width, height};
    DrawRectangleRounded(list, 0.1f, 6, t.card);
    DrawRectangleRoundedLinesEx(list, 0.1f, 6, 1, t.line);
    for (std::size_t i = 0; i < config_.maps.size(); ++i) {
        const Rectangle row{list.x, list.y + rowHeight * static_cast<float>(i), list.width,
                            rowHeight};
        const bool chosen = static_cast<int>(i) == settings.mapIndex;
        const bool over = CheckCollisionPointRec(mouse, row);
        if (over || chosen) {
            DrawRectangleRounded({row.x + 3, row.y + 3, row.width - 6, row.height - 6}, 0.2f, 6,
                                 chosen ? t.accent : t.controlHover);
        }
        drawMiddle(config_.maps[i].name, row.x + 12, row.y + rowHeight / 2, TextStyle::Body,
                   chosen ? t.accentText : t.text);
        if (clickedNow && over) {
            settings.mapIndex = static_cast<int>(i);
        }
    }
    if (clickedNow) {
        mapListOpen_ = false;  // any click closes it: on a map (chosen above) or anywhere else
    }
}

}  // namespace ff
