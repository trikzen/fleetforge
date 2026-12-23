#pragma once

#include "apps/app/widgets.hpp"
#include "engine/config.hpp"
#include "engine/stress_test.hpp"
#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff {

// The two pages of the app, in the order of the tabs in the top bar.
enum class Tab { Simulation, Analytics };

// Everything the user can set. The keyboard and the panel both edit a copy of this; the app
// then compares it with the old one and applies what changed.
struct Settings {
    Tab tab = Tab::Simulation;  // which page is on screen; the simulation runs on both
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
    bool variableTravel = false;
    int slowStepPercent = 0;
    bool forecasting = false;
    BatteryBars batteryBars = BatteryBars::LowOrCharging;
    int mapIndex = 0;    // index in Config::maps
    ThemeKind theme = ThemeKind::Light;
};

// Buttons that do something once, rather than change a setting.
struct PanelClicks {
    bool rushHour = false;
    bool breakRobot = false;
    bool stressTest = false;  // start it, or stop it if it is running
    bool reset = false;       // a fresh run: tick 0, every simulation setting back to default
};

// The top bar (tabs, pause, speed, and what is running) and, on the Simulation tab, the cards on
// the right (fleet, orders, map, things that go wrong, appearance, experiments). It never touches the simulation: it only edits
// the settings and reports clicks. The counters and the stress test are handed to it to show.
class ControlPanel {
public:
    explicit ControlPanel(const Config& config);

    PanelClicks draw(Rectangle topBar, Rectangle cards, const Theme& theme, Settings& settings,
                     const Counters& counters, const StressTest& stress);

    // True while the map list is open; clicks belong to the list then.
    bool isMapListOpen() const { return mapListOpen_; }

private:
    void drawTopBar(Rectangle area, Settings& settings, const Counters& counters,
                    PanelClicks& clicks);
    void drawCounters(Rectangle area, float x, const Counters& counters);  // Simulation tab
    void drawRunSetup(Rectangle area, const Settings& settings);           // Analytics tab
    void drawMapList(Settings& settings);

    const Config& config_;
    Widgets widgets_;
    bool mapListOpen_ = false;
    Rectangle mapBox_{};  // where the map picker was drawn, for the list that opens under it
};

}  // namespace ff
