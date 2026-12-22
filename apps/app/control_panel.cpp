#include "apps/app/control_panel.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "raygui.h"

namespace ff {

namespace {

constexpr float kPadding = 20;
constexpr float kControlHeight = 34;
constexpr float kGap = 8;        // between controls
constexpr float kLabelGap = 6;   // between a label and its control
constexpr float kShadow = 4;     // hard shadow, like the buttons in old games
constexpr int kBorder = 3;
constexpr int kFontSize = 20;    // twice the pixel font's own size, so it stays sharp

// The choices of every on/off switch. Made once and reused: building the list anew in each call
// is fine C++, but makes GCC 15 give a false -Wfree-nonheap-object warning here.
const std::vector<std::string>& offOn() {
    static const std::vector<std::string> names = {"Off", "On"};  // built on the first call
    return names;
}

void setColour(int control, int property, Color colour) {
    GuiSetStyle(control, property, ColorToInt(colour));
}

// raygui keeps one global style, so set it from the theme before drawing.
void applyStyle(const Theme& theme) {
    GuiSetStyle(DEFAULT, TEXT_SIZE, kFontSize);
    GuiSetStyle(DEFAULT, TEXT_SPACING, kFontSize / 10);
    setColour(DEFAULT, BACKGROUND_COLOR, theme.control);  // behind the open map list
    setColour(DEFAULT, LINE_COLOR, theme.border);         // and round it
    for (const int control : {BUTTON, TOGGLE, SLIDER, DROPDOWNBOX}) {
        GuiSetStyle(control, BORDER_WIDTH, kBorder);
        for (const int border :
             {BORDER_COLOR_NORMAL, BORDER_COLOR_FOCUSED, BORDER_COLOR_PRESSED}) {
            setColour(control, border, theme.border);
        }
        setColour(control, BASE_COLOR_NORMAL, theme.control);
        setColour(control, TEXT_COLOR_NORMAL, theme.panelText);
        setColour(control, BASE_COLOR_FOCUSED, theme.controlHover);  // mouse over it
        setColour(control, TEXT_COLOR_FOCUSED, theme.panelText);
        setColour(control, BASE_COLOR_PRESSED, theme.selected);
        setColour(control, TEXT_COLOR_PRESSED, theme.selectedText);
    }
    // A slider's own colours: the track, and the filled part.
    setColour(SLIDER, BASE_COLOR_NORMAL, theme.track);
    setColour(SLIDER, TEXT_COLOR_FOCUSED, theme.selected);
}

// Draws the panel from top to bottom, keeping track of how far down it is.
class Column {
public:
    Column(Rectangle area, const Theme& theme)
        : theme_(theme), x_(area.x + kPadding), y_(area.y + kPadding),
          width_(area.width - 2 * kPadding) {}

    void line() {
        y_ += kGap / 2;
        DrawRectangleRec({x_, y_, width_, static_cast<float>(kBorder)}, theme_.border);
        y_ += kBorder + kGap;
    }

    // A label on the left and, for sliders, the value on the right.
    void label(const std::string& text, const std::string& value = "") {
        const int x = static_cast<int>(x_);
        const int y = static_cast<int>(y_);
        DrawText(text.c_str(), x, y, kFontSize, theme_.panelText);
        DrawText(value.c_str(), x + static_cast<int>(width_) - MeasureText(value.c_str(), kFontSize),
                 y, kFontSize, theme_.panelText);
        y_ += kFontSize + kLabelGap;
    }

    void hint(const std::string& text) {
        DrawText(text.c_str(), static_cast<int>(x_), static_cast<int>(y_), kFontSize,
                 theme_.panelHint);
        y_ += kFontSize + 4;
    }

    bool button(const std::string& text) { return GuiButton(nextControl(), text.c_str()) != 0; }

    // A row of buttons of which one is chosen. Returns the index of the chosen one.
    int choice(const std::vector<std::string>& names, int current) {
        Rectangle button = nextControl();
        button.width /= static_cast<float>(names.size());
        int chosen = current;
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            // The chosen button keeps its colour under the mouse. raygui would show it in the
            // hover colour, so right after a click it would look as if nothing was chosen.
            bool active = i == current;
            setColour(TOGGLE, BASE_COLOR_FOCUSED, active ? theme_.selected : theme_.controlHover);
            setColour(TOGGLE, TEXT_COLOR_FOCUSED, active ? theme_.selectedText : theme_.panelText);
            GuiToggle(button, names[static_cast<std::size_t>(i)].c_str(), &active);
            if (active && i != current) {
                chosen = i;
            }
            button.x += button.width;
        }
        return chosen;
    }

    // A label with a row of choices next to it, on one line. Returns the index of the chosen one.
    int labelledChoice(const std::string& text, const std::vector<std::string>& names,
                       int current) {
        DrawText(text.c_str(), static_cast<int>(x_),
                 static_cast<int>(y_ + (kControlHeight - kFontSize) / 2), kFontSize,
                 theme_.panelText);
        const float x = x_;
        const float width = width_;
        x_ += width / 2;  // only the right half, for as long as this control takes
        width_ = width / 2;
        const int chosen = choice(names, current);
        x_ = x;
        width_ = width;
        return chosen;
    }

    // A label and a value on the left, a slider on the right, on one line.
    double labelledSlider(const std::string& text, const std::string& value, double current,
                          double min, double max) {
        const int textY = static_cast<int>(y_ + (kControlHeight - kFontSize) / 2);
        DrawText(text.c_str(), static_cast<int>(x_), textY, kFontSize, theme_.panelText);
        const int valueRight = static_cast<int>(x_ + width_ / 2) - 8;
        DrawText(value.c_str(), valueRight - MeasureText(value.c_str(), kFontSize), textY,
                 kFontSize, theme_.panelText);
        float edited = static_cast<float>(current);
        GuiSliderBar({x_ + width_ / 2, y_ + (kControlHeight - 18) / 2, width_ / 2, 18}, nullptr,
                     nullptr, &edited, static_cast<float>(min), static_cast<float>(max));
        y_ += kControlHeight + kGap;
        return edited;
    }

    double slider(double value, double min, double max) {
        float edited = static_cast<float>(value);
        GuiSliderBar({x_, y_, width_, 18}, nullptr, nullptr, &edited, static_cast<float>(min),
                     static_cast<float>(max));
        y_ += 18 + kGap;
        return edited;
    }

    // Reserves a full-width row for one control and draws its shadow.
    Rectangle nextControl() {
        const Rectangle bounds{x_, y_, width_, kControlHeight};
        DrawRectangleRec({x_ + kShadow, y_ + kShadow, width_, kControlHeight}, theme_.border);
        y_ += kControlHeight + kGap;
        return bounds;
    }

private:
    const Theme& theme_;
    float x_;
    float y_;
    float width_;
};

}  // namespace

ControlPanel::ControlPanel(const Config& config) : config_(config) {}

// The second column: the v1.3 switches, each off by default.
void ControlPanel::drawExperiments(Rectangle area, const Theme& theme, Settings& settings) {
    Column column(area, theme);
    column.label("Experiments");
    column.line();
    settings.popularShelves =
        column.labelledChoice("Popular", offOn(), settings.popularShelves ? 1 : 0) == 1;
    char skew[16];
    std::snprintf(skew, sizeof skew, "%.1f", settings.shelfSkew);  // one decimal, like 1.0
    const double edited =
        column.labelledSlider("Skew", skew, settings.shelfSkew, 0, config_.maxShelfSkew);
    settings.shelfSkew = std::round(edited / config_.shelfSkewStep) * config_.shelfSkewStep;
    column.hint("Dark shelf = more orders");
}

PanelClicks ControlPanel::draw(Rectangle area, const Theme& theme, Settings& settings) {
    PanelClicks clicks;
    applyStyle(theme);
    DrawRectangleRec(area, theme.panel);
    DrawRectangleRec({area.x, area.y, kShadow, area.height}, theme.border);
    // Two columns side by side, with a line between them. The first has the controls from
    // before v1.3, the second the v1.3 experiment switches. Rearranging comes with the new looks.
    const float columnWidth = static_cast<float>(config_.panelWidth);
    const Rectangle firstArea{area.x, area.y, columnWidth, area.height};
    const Rectangle secondArea{area.x + columnWidth, area.y, area.width - columnWidth, area.height};
    DrawRectangleRec({secondArea.x, area.y, kShadow, area.height}, theme.border);

    // While the map list is open it lies over other controls, so those must ignore the mouse.
    if (mapListOpen_) {
        GuiLock();
    }
    drawExperiments(secondArea, theme, settings);
    Column column(firstArea, theme);

    if (column.button(settings.paused ? "Play" : "Pause")) {
        settings.paused = !settings.paused;
    }

    // Sliders give fractions, so each one is rounded: to a whole speed, to whole robots, to
    // steps of the order rate. One step past the top speed, the speed slider means "max".
    const bool atMax = settings.speed == Config::kMaxSpeed;
    const int maxStep = config_.maxSliderSpeed + 1;
    column.label("Speed", atMax ? "Max" : std::to_string(settings.speed) + "x");
    const int step = static_cast<int>(
        std::lround(column.slider(atMax ? maxStep : settings.speed, 1, maxStep)));
    settings.speed = step == maxStep ? Config::kMaxSpeed : step;
    column.line();

    column.label("Robots", std::to_string(settings.robotCount));
    settings.robotCount =
        static_cast<int>(std::lround(column.slider(settings.robotCount, 1, config_.maxRobots)));
    column.label("Orders per minute", std::to_string(std::lround(settings.ordersPerMinute)));
    const double rate = column.slider(settings.ordersPerMinute, 0, config_.maxOrdersPerMinute);
    settings.ordersPerMinute = std::round(rate / config_.orderRateStep) * config_.orderRateStep;
    column.line();

    column.label("Strategy");
    settings.strategy = static_cast<StrategyKind>(
        column.choice({"Nearest", "Auction", "Global"}, static_cast<int>(settings.strategy)));
    column.label("Pathfinding");
    settings.pathfinding = static_cast<PathfindingKind>(
        column.choice({"Plain A*", "Cooperative"}, static_cast<int>(settings.pathfinding)));

    settings.battery = column.labelledChoice("Battery", offOn(), settings.battery ? 1 : 0) == 1;
    settings.batteryBars = static_cast<BatteryBars>(column.labelledChoice(
        "Bars", {"Off", "Low", "All"}, static_cast<int>(settings.batteryBars)));

    column.label("Map");
    const Rectangle mapBox = column.nextControl();  // drawn last, see below

    column.label("Theme");
    std::vector<std::string> themeNames;
    for (const ThemeKind kind : kAllThemes) {
        themeNames.push_back(themeFor(kind).name);
    }
    settings.theme =
        static_cast<ThemeKind>(column.choice(themeNames, static_cast<int>(settings.theme)));
    column.line();

    clicks.rushHour =
        column.button("Rush hour: +" + std::to_string(config_.rushHourOrders) + " orders");
    settings.breakdowns =
        column.labelledChoice("Breakdowns", offOn(), settings.breakdowns ? 1 : 0) == 1;
    const double often =
        column.labelledSlider("Often", std::to_string(settings.breakdownsPerHour) + "/h",
                              settings.breakdownsPerHour, 1, config_.maxBreakdownsPerHour);
    settings.breakdownsPerHour = static_cast<int>(std::lround(often));
    const double repair =
        column.labelledSlider("Repair", std::to_string(settings.repairSeconds) + " s",
                              settings.repairSeconds, config_.repairSecondsStep,
                              config_.maxRepairSeconds);
    settings.repairSeconds = static_cast<int>(std::lround(repair / config_.repairSecondsStep)) *
                             config_.repairSecondsStep;
    clicks.breakRobot = column.button("Break a robot");
    column.hint("Click a robot: break/fix");

    // The map list goes last, so that when it is open it covers what is below it.
    GuiUnlock();
    std::string mapNames;  // raygui wants one text with ';' between the names
    for (const MapPreset& map : config_.maps) {
        mapNames += mapNames.empty() ? "" : ";";
        mapNames += map.name;
    }
    if (GuiDropdownBox(mapBox, mapNames.c_str(), &settings.mapIndex, mapListOpen_) != 0) {
        mapListOpen_ = !mapListOpen_;
    }
    return clicks;
}

}  // namespace ff
