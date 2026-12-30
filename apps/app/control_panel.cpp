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
#include "apps/app/setting_rows.hpp"
#include "render/logo.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

namespace ff {

namespace {

constexpr float kTopBarPad = 20;
constexpr float kPanelPad = 16;    // round the two columns of cards
constexpr float kCardGap = 12;     // between cards, and between the columns
constexpr float kSpeedSlider = 60;     // at 1360 wide; in a wider window it is longer
constexpr float kMinSpeedSlider = 50;
constexpr float kMaxSpeedSlider = 170;
constexpr float kRoomForWords = 180;   // Pause and Reset get their words in a window this much wider
constexpr float kIconButton = 38;

// In the order of the Tab enum.
const std::vector<std::string> kTabNames = {"Simulation", "Analytics", "Map editor"};

// Ids that tell the sliders apart while one is dragged.
enum SliderId { kSpeed, kRobots, kOrderRate, kSkew, kPerTrip, kOften, kRepair, kSlowSteps };

// And the number boxes, while one is typed in.
enum NumberBoxId { kSeedBox };

// Two columns fill Config::panelWidth; a third one is as wide as those.
float columnWidthOf(const Config& config) {
    return (static_cast<float>(config.panelWidth) - 2 * kPanelPad - kCardGap) / 2;
}

constexpr float kRandomButton = 84;  // width of the seed's Random button

// What the chosen strategy and pathfinding do, starting with the full name. In the order of their
// enums, like the names of the buttons.
const std::vector<std::string> kStrategyHints = {
    "Nearest robot: the closest robot gets each order.",
    "Auction: robots bid, and the lowest bid wins.",
    "Global auction: looks at all waiting orders and free robots together, and picks the pairing "
    "with the lowest total cost."};
const std::vector<std::string> kPathfindingHints = {
    "Plain A*: each robot plans its route alone.",
    "Cooperative A*: the whole fleet plans together."};

// Behind the "i" of a setting.
const std::string kBatchingInfo =
    "Robots collect several orders in one trip before heading to the drop-off. They only do it when "
    "more orders are waiting than there are free robots.";
const std::string kForecastingInfo =
    "Robots without an order wait next to the shelves that will probably get the next ones.";
const std::string kPopularInfo =
    "A few shelves get most of the orders. Skew sets how uneven it is.";
const std::string kTravelInfo =
    "Some steps take longer, at random. Slow sets how many.";
const std::string kSeedInfo =
    "Decides everything random, like which shelf gets an order. The same seed and settings always "
    "give the same run.";

std::string oneDecimal(double value) {
    char text[16];
    std::snprintf(text, sizeof text, "%.1f", value);
    return text;
}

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

// For the button that goes to the light theme.
void sunIcon(Vector2 at, Color colour) {
    DrawCircleV(at, 3.5f, colour);
    constexpr int kRays = 8;
    for (int i = 0; i < kRays; ++i) {
        const float angle = 2 * PI * static_cast<float>(i) / kRays;
        const Vector2 way{std::cos(angle), std::sin(angle)};
        DrawLineEx({at.x + way.x * 5.5f, at.y + way.y * 5.5f},
                   {at.x + way.x * 8.5f, at.y + way.y * 8.5f}, 1.8f, colour);
    }
}

// And to the dark one: a circle with a bite out of it, in the colour of the button behind it.
void moonIcon(Vector2 at, Color colour, Color behind) {
    DrawCircleV({at.x - 0.5f, at.y + 0.5f}, 7.5f, colour);
    DrawCircleV({at.x + 3, at.y - 2.5f}, 6.5f, behind);
}

void playIcon(Vector2 at, Color colour) {
    DrawTriangle({at.x - 4, at.y - 6}, {at.x - 4, at.y + 6}, {at.x + 6, at.y}, colour);
}

void boltIcon(Vector2 at, Color colour) {
    drawBolt(at, 22, colour);
}

}  // namespace

ControlPanel::ControlPanel(const Config& config) : config_(config) {}

PanelClicks ControlPanel::draw(Rectangle topBar, Rectangle area, const Theme& theme,
                               Settings& settings, const Counters& counters,
                               bool helpOpen, int columns) {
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

    const std::vector<PanelCard> all = cards(settings, clicks);
    const float up = scroll_.begin(area, size(columns, settings).height);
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
    widgets_.drawTip({area.x, area.y, area.width, area.height});
    return clicks;
}

PanelSize ControlPanel::size(int columns, const Settings& settings) {
    Settings unchanged = settings;  // measuring changes nothing, but the cards want to be able to
    // With the slider that only shows while batching is on, and the longest description. Otherwise a
    // click on those could change the size of everything on screen, see chooseLayout().
    unchanged.batching = true;
    unchanged.strategy = StrategyKind::GlobalAuction;
    PanelClicks none;
    std::vector<float> heights(static_cast<std::size_t>(columns), 0.0f);
    for (const PanelCard& card : cards(unchanged, none)) {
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
std::vector<ControlPanel::PanelCard> ControlPanel::cards(Settings& settings, PanelClicks& clicks) {
    std::vector<PanelCard> all;
    // The numbers: which column it is in, of two and of three.
    all.push_back({0, 0, [&](Card& c) {
        c.title("FLEET");
        const double robots = c.slider("Robots", std::to_string(settings.robotCount), kRobots,
                                       settings.robotCount, 1, config_.maxRobots);
        settings.robotCount = static_cast<int>(std::lround(robots));
        settings.strategy = static_cast<StrategyKind>(c.choice(
            "Strategy", kStrategyNames, static_cast<int>(settings.strategy)));
        c.hint(kStrategyHints[static_cast<std::size_t>(settings.strategy)]);
        settings.pathfinding = static_cast<PathfindingKind>(c.choice(
            "Pathfinding", kPathfindingNames, static_cast<int>(settings.pathfinding)));
        c.hint(kPathfindingHints[static_cast<std::size_t>(settings.pathfinding)]);
        settings.forecasting = c.toggle("Forecasting", settings.forecasting, kForecastingInfo);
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
        // From before the switch: a click on it counts from the next frame, because the card's
        // background is already drawn without (or with) this row.
        const bool batching = settings.batching;
        settings.batching = c.toggle("Batch orders", settings.batching, kBatchingInfo);
        if (batching) {
            const double most = c.subSlider("Max orders per trip", std::to_string(settings.ordersPerTrip),
                                            kPerTrip, settings.ordersPerTrip,
                                            config_.minOrdersPerTrip, config_.maxOrdersPerTrip, true);
            settings.ordersPerTrip = static_cast<int>(std::lround(most));
        }
        settings.popularShelves =
            c.toggle("Popular shelves", settings.popularShelves, kPopularInfo);
        const double skew = c.subSlider("Skew", oneDecimal(settings.shelfSkew), kSkew,
                                        settings.shelfSkew, 0, config_.maxShelfSkew,
                                        settings.popularShelves);
        settings.shelfSkew = std::round(skew / config_.shelfSkewStep) * config_.shelfSkewStep;
        clicks.rushHour =
            c.button("Rush hour: +" + std::to_string(config_.rushHourOrders) + " orders", boltIcon);
    }});
    all.push_back({1, 0, [&](Card& c) {
        c.title("MAP AND SEED");
        mapBox_ = c.reserve(kButtonHeight);
        seedRow_ = c.reserve(kButtonHeight);
    }});
    all.push_back({1, 2, [&](Card& c) {
        c.title("THINGS THAT GO WRONG");
        settings.battery = c.toggle("Battery", settings.battery);
        settings.variableTravel = c.toggle("Variable travel times", settings.variableTravel, kTravelInfo);
        const double slow =
            c.subSlider("Slow", std::to_string(settings.slowStepPercent) + "%", kSlowSteps,
                        settings.slowStepPercent, 0, config_.maxSlowStepPercent,
                        settings.variableTravel);
        settings.slowStepPercent =
            static_cast<int>(std::lround(slow / config_.slowStepPercentStep)) *
            config_.slowStepPercentStep;
        settings.breakdowns = c.toggle("Breakdowns", settings.breakdowns);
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
        c.hint("Click a robot to break or fix it");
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
    const float sliderWidth = std::clamp(kSpeedSlider + extra / 8, kMinSpeedSlider, kMaxSpeedSlider);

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
        const Rectangle box{x, area.y, measureText(kTabNames[i], TextStyle::Body).x + 24,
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
    const Rectangle themeButton{helpButton_.x - 8 - kButtonHeight, top, kButtonHeight, kButtonHeight};
    drawThemeButton(themeButton, settings);
    const float right = themeButton.x - 14;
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

    drawMiddle("Speed", x, middle, TextStyle::Body, t.text);
    x += measureText("Speed", TextStyle::Body).x + 12;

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
    x += 36;  // room for "Max", and a gap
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

// Goes to the next theme, as the T key does. The icon is what a click gives you.
void ControlPanel::drawThemeButton(Rectangle box, Settings& settings) {
    const Theme& t = widgets_.theme();
    const Vector2 middle{box.x + box.width / 2, box.y + box.height / 2};
    const bool dark = settings.theme == ThemeKind::Dark;
    const bool pressed = widgets_.button(box, "");
    if (dark) {
        sunIcon(middle, t.text);
    } else {
        moonIcon(middle, t.text, widgets_.hovered(box) ? t.controlHover : t.control);
    }
    if (pressed) {
        settings.theme = nextTheme(settings.theme);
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
    widgets_.info({box.x + box.width - 16, box.y + box.height / 2}, kSeedInfo);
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
