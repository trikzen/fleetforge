#pragma once

#include <cstdint>
#include <string>

#include "apps/app/widgets.hpp"
#include "engine/config.hpp"
#include "engine/stress_test.hpp"
#include "raylib.h"
#include "render/renderer.hpp"
#include "render/theme.hpp"

namespace ff {

// The pages of the app, in the order of the tabs in the top bar.
enum class Tab { Simulation, Analytics, MapEditor };

// Everything the user can set. The keyboard and the panel both edit a copy of this; the app
// then compares it with the old one and applies what changed.
struct Settings {
    Tab tab = Tab::Simulation;  // which page is on screen; the simulation runs on all of them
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
    std::uint32_t seed = 0;  // changing it, like the map, starts a fresh run
    ThemeKind theme = ThemeKind::Light;
};

// Buttons that do something once, rather than change a setting.
struct PanelClicks {
    bool rushHour = false;
    bool breakRobot = false;
    bool stressTest = false;  // start it, or stop it if it is running
    bool fullScreen = false;  // go full screen, or back
    bool help = false;        // the "?" button
    bool home = false;        // the name at the top left: back to the welcome screen
    bool overHome = false;    // the mouse is on it, so it gets the pointing hand
    bool reset = false;       // a fresh run: tick 0, every simulation setting back to default
};

// The top bar (tabs, pause, speed, and what is running) and, on the Simulation tab, the cards on
// the right (fleet, orders, map, things that go wrong, appearance, experiments). It never touches the simulation: it only edits
// the settings and reports clicks. The counters and the stress test are handed to it to show.
class ControlPanel {
public:
    explicit ControlPanel(const Config& config);

    PanelClicks draw(Rectangle topBar, Rectangle cards, const Theme& theme, Settings& settings,
                     const Counters& counters, const StressTest& stress, bool helpOpen);

    // The part of the top bar that was left empty: on the Map editor tab there is no run to
    // control, so that page puts its own buttons there.
    Rectangle freeBar() const { return freeBar_; }
    // Where the "?" button is: its card opens under it.
    Rectangle helpButton() const { return helpButton_; }
    // True while the map list is open; clicks belong to the list then.
    bool isMapListOpen() const { return mapListOpen_; }
    // True while a number is being typed in the seed box; the keys are not shortcuts then.
    bool isTyping() const { return widgets_.typing(); }

private:
    void drawTopBar(Rectangle area, Settings& settings, const Counters& counters,
                    bool helpOpen, PanelClicks& clicks);
    // Both go between `leftEnd` and `right`, and end at `right`, before the "?" button.
    void drawCounters(Rectangle area, float leftEnd, float right,
                      const Counters& counters);  // Simulation tab
    void drawRunSetup(Rectangle area, float leftEnd, float right,
                      const Settings& settings);  // Analytics tab
    void drawMapList(Settings& settings, float bottom);  // the list stays above `bottom`
    void drawSeedRow(Settings& settings);

    const Config& config_;
    Widgets widgets_;
    bool mapListOpen_ = false;
    Rectangle freeBar_{};
    Rectangle helpButton_{};
    Rectangle mapBox_{};  // where the map picker was drawn, for the list that opens at it
    Rectangle seedRow_{};  // where the seed box and its Random button go
    std::string seedText_;  // what is in the seed box while you type
};

}  // namespace ff
