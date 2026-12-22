#pragma once

#include "engine/config.hpp"
#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff {

// Everything the user can set. The keyboard and the panel both edit a copy of this; the app
// then compares it with the old one and applies what changed.
struct Settings {
    bool paused = false;
    int speed = 1;       // 1x, 5x, 20x... or Config::kMaxSpeed
    int robotCount = 0;
    double ordersPerMinute = 0;
    StrategyKind strategy = StrategyKind::Auction;
    PathfindingKind pathfinding = PathfindingKind::Cooperative;
    bool battery = false;
    bool breakdowns = false;
    int repairSeconds = 0;
    int breakdownsPerHour = 0;  // per robot, per hour of driving at 1x
    bool popularShelves = false;
    double shelfSkew = 0;
    BatteryBars batteryBars = BatteryBars::LowOrCharging;
    int mapIndex = 0;    // index in Config::maps
    ThemeKind theme = ThemeKind::Light;
};

// Buttons that do something once, rather than change a setting.
struct PanelClicks {
    bool rushHour = false;
    bool breakRobot = false;
};

// The control panel next to the map, drawn with raygui. It never touches the simulation:
// it only edits the settings and reports clicks.
//
// raygui is "immediate mode": there are no button objects. Each frame we call GuiButton(),
// which draws the button and returns whether it was clicked this frame.
class ControlPanel {
public:
    explicit ControlPanel(const Config& config);

    PanelClicks draw(Rectangle area, const Theme& theme, Settings& settings);

    // True while the map list is open; clicks belong to the list then.
    bool isMapListOpen() const { return mapListOpen_; }

private:
    void drawExperiments(Rectangle area, const Theme& theme, Settings& settings);

    const Config& config_;
    bool mapListOpen_ = false;
};

}  // namespace ff
