#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "apps/app/analytics_tab.hpp"
#include "apps/app/control_panel.hpp"
#include "apps/app/fps_counter.hpp"
#include "apps/app/help_card.hpp"
#include "apps/app/map_list.hpp"
#include "apps/app/panel_divider.hpp"
#include "apps/app/save_csv.hpp"
#include "apps/app/saved_runs.hpp"
#include "apps/app/screens.hpp"
#include "apps/app/shortcuts.hpp"
#include "apps/app/ui_layout.hpp"
#include "apps/app/view_switch.hpp"
#include "apps/app/welcome.hpp"
#include "editor/ui/map_editor.hpp"
#include "engine/config.hpp"
#include "engine/run_summary.hpp"
#include "engine/run_timeline.hpp"
#include "engine/simulation.hpp"
#include "engine/warehouse_scenario.hpp"
#include "loaders/text_map_loader.hpp"
#include "raylib.h"
#include "render/3d/view3d.hpp"
#include "render/full_screen.hpp"
#include "render/graphics_card.hpp"
#include "render/renderer.hpp"
#include "render/screen_scale.hpp"
#include "render/text.hpp"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

namespace {

// The Analytics and Map editor tabs with their top bar, in layout pixels.
constexpr Vector2 kSmallestPage = {1360, 560};

// The slider's breakdowns per hour of driving, as the simulation's steps between breakdowns.
int stepsBetweenBreakdowns(const ff::Config& config, int perHour) {
    return static_cast<int>(std::lround(3600 * config.ticksPerSecond / perHour));
}

ff::Settings startSettings(const ff::Config& config) {
    ff::Settings settings;
    settings.robotCount = config.robotCount;
    settings.ordersPerMinute = config.ordersPerMinute;
    settings.strategy = config.strategy;
    settings.pathfinding = config.pathfinding;
    settings.battery = config.battery;
    settings.breakdowns = config.breakdowns;
    // Steps between breakdowns, turned into breakdowns per hour of driving: a robot drives one
    // step per tick.
    settings.breakdownsPerHour = static_cast<int>(
        std::lround(3600 * config.ticksPerSecond / config.stepsBetweenBreakdowns));
    settings.repairSeconds =
        static_cast<int>(std::lround(config.repairTicks / config.ticksPerSecond));
    settings.popularShelves = config.popularShelves;
    settings.shelfSkew = config.shelfSkew;
    settings.variableTravel = config.variableTravel;
    settings.slowStepPercent = config.slowStepPercent;
    settings.forecasting = config.forecasting;
    settings.batching = config.batching;
    settings.ordersPerTrip = config.ordersPerTrip;
    settings.mapIndex = config.startMap;
    settings.seed = config.seed;
    settings.theme = config.theme;
    settings.realistic = config.realistic;
    settings.shift = config.shift;
    settings.view3d = config.view3d;
    settings.brightness = {config.dayBrightness, config.nightBrightness};
    return settings;
}

// The engine doesn't know the panel's Settings, so this puts them into its own Config.
ff::Config configFor(ff::Config config, const ff::Settings& settings) {
    config.startMap = settings.mapIndex;
    config.seed = settings.seed;
    config.robotCount = settings.robotCount;
    config.ordersPerMinute = settings.ordersPerMinute;
    config.strategy = settings.strategy;
    config.pathfinding = settings.pathfinding;
    config.battery = settings.battery;
    config.breakdowns = settings.breakdowns;
    config.stepsBetweenBreakdowns = stepsBetweenBreakdowns(config, settings.breakdownsPerHour);
    config.repairTicks = static_cast<int>(std::lround(settings.repairSeconds * config.ticksPerSecond));
    config.popularShelves = settings.popularShelves;
    config.shelfSkew = settings.shelfSkew;
    config.variableTravel = settings.variableTravel;
    config.slowStepPercent = settings.slowStepPercent;
    config.forecasting = settings.forecasting;
    config.batching = settings.batching;
    config.ordersPerTrip = settings.ordersPerTrip;
    return config;
}

// A fresh run: this map, the current settings, and the seed in them.
ff::Simulation makeSimulation(const ff::Config& config, const ff::Settings& settings,
                              const std::vector<ff::Map>& maps) {
    return ff::Simulation(maps[static_cast<std::size_t>(settings.mapIndex)],
                          std::make_unique<ff::WarehouseScenario>(), configFor(config, settings));
}

// Everything the main loop needs to remember between frames.
struct App {
    // Members are built in the order they are declared, so sim can use the ones above it.
    App(const ff::Config& c, std::vector<ff::Map> loadedMaps)
        : config(c),
          maps(std::move(loadedMaps)),
          settings(startSettings(config)),
          sim(makeSimulation(config, settings, maps)),
          timeline(configFor(config, settings)),
          renderer(ff::makeRenderer(settings.theme, settings.realistic, settings.shift)),
          panel(config),
          editor("My warehouse", sim.map(), "maps"),
          saved(config.maxSavedRuns) {}

    ff::Config config;
    std::vector<ff::Map> maps;  // same order as config.maps; addMap() adds to both
    ff::Screens screens;       // welcome screen or warehouse, and the help card
    int columns = 2;           // of cards in the panel, if you don't drag it; see chooseLayout()
    ff::PanelDivider divider;
    ff::FpsCounter fps;
    ff::HelpCard help;
    int cursor = MOUSE_CURSOR_DEFAULT;  // what the mouse looks like now
    ff::Settings settings;
    ff::Simulation sim;
    ff::RunTimeline timeline;  // the numbers behind the charts, for the run in sim
    std::unique_ptr<ff::Renderer> renderer;
    std::unique_ptr<ff::view3d::View3D> view3d;  // made when you first look at it
    ff::ViewSwitch viewSwitch;
    ff::ControlPanel panel;
    ff::AnalyticsTab analytics;
    ff::editor::MapEditor editor;
    ff::SavedRuns saved;                      // the run cards; gone when the app closes
    std::optional<ff::HeadlessSeeds> headless;  // the run of a Run button, if any
    std::string headlessError;
    std::string exported;                     // what the last Export CSV did,
    std::vector<int> exportedIds;             // and with which run cards
    double unsimulatedSeconds = 0;  // real time that hasn't been turned into ticks yet
};

// The numbers in the list of shortcuts are raylib's. It can't use the names itself, see there.
static_assert(KEY_SPACE == ' ' && KEY_ONE == '1' && KEY_R == 'R' && KEY_ESCAPE == 256 &&
              KEY_F11 == 300 && KEY_TAB == 258);

// Does what one shortcut does. `which` is the how-manieth of its keys, for 1 to 4.
void runShortcut(App& app, ff::Action action, int which, ff::Settings& settings, bool& reset) {
    // The next of `count` values, and after the last one the first again.
    const auto next = [](auto value, std::size_t count) {
        return static_cast<decltype(value)>((static_cast<int>(value) + 1) % static_cast<int>(count));
    };
    switch (action) {
        case ff::Action::Pause: settings.paused = !settings.paused; break;
        case ff::Action::Reset: reset = true; break;  // not a setting: see UpdateDrawFrame
        case ff::Action::Speed:
            settings.speed = app.config.speeds[static_cast<std::size_t>(which)];
            break;
        case ff::Action::NextStrategy:
            settings.strategy = next(settings.strategy, ff::kAllStrategies.size());
            break;
        case ff::Action::SwitchPathfinding:
            settings.pathfinding = settings.pathfinding == ff::PathfindingKind::Cooperative
                                       ? ff::PathfindingKind::PlainAStar
                                       : ff::PathfindingKind::Cooperative;
            break;
        case ff::Action::Battery: settings.battery = !settings.battery; break;
        case ff::Action::Breakdowns: settings.breakdowns = !settings.breakdowns; break;
        case ff::Action::PopularShelves: settings.popularShelves = !settings.popularShelves; break;
        case ff::Action::VariableTravel: settings.variableTravel = !settings.variableTravel; break;
        case ff::Action::Forecasting: settings.forecasting = !settings.forecasting; break;
        case ff::Action::Batching: settings.batching = !settings.batching; break;
        case ff::Action::NextTheme:
            settings.theme = ff::nextTheme(settings.theme);
            break;
        case ff::Action::Realistic: settings.realistic = !settings.realistic; break;
        case ff::Action::NextShift:
            settings.shift = next(settings.shift, ff::kAllShifts.size());
            break;
        case ff::Action::View3D: settings.show3D(!settings.in3D()); break;
        case ff::Action::NextCamera:
            if (settings.in3D()) {
                settings.camera = next(settings.camera, 3);
            }
            break;
        case ff::Action::NextRobot:
            if (settings.in3D() && app.view3d) {
                if (settings.camera == ff::view3d::CameraMode::Free) {
                    settings.camera = ff::view3d::CameraMode::Follow;
                } else {
                    app.view3d->followNext(app.sim);
                }
            }
            break;
        // In the browser, F11 and Escape are the browser's own keys for full screen.
        case ff::Action::FullScreen:
#if !defined(__EMSCRIPTEN__)
            ff::toggleFullScreen();
#endif
            break;
        case ff::Action::Escape: {
            const bool closedCard = app.screens.closeHelp();
#if !defined(__EMSCRIPTEN__)
            if (!closedCard && ff::isFullScreen()) {
                ff::toggleFullScreen();
            }
#else
            static_cast<void>(closedCard);  // not used here, and that is fine
#endif
            break;
        }
    }
}

// All shortcuts are in apps/app/shortcuts.cpp. Returns whether R, the reset, was pressed.
bool handleKeys(App& app, ff::Settings& settings) {
    const ff::Place place = app.screens.onWelcome()                     ? ff::Place::Welcome
                            : app.settings.tab == ff::Tab::MapEditor ? ff::Place::MapEditor
                                                                     : ff::Place::Run;
    // While a seed or a name is typed, 1 to 4 are digits and R is just a letter, not shortcuts.
    const bool typing = app.panel.isTyping() || app.editor.isTyping();
    bool reset = false;
    for (const ff::Shortcut& shortcut : ff::appShortcuts()) {
        for (int i = 0; i < shortcut.count; ++i) {
            if (IsKeyPressed(shortcut.key + i) && ff::works(shortcut, place, typing)) {
                runShortcut(app, shortcut.action, i, settings, reset);
            }
        }
    }
    return reset;
}

// The mouse arrow, or another cursor.
void showCursor(App& app, int cursor) {
    if (cursor != app.cursor) {  // only when it changes: on the desktop raylib makes a new one each time
        SetMouseCursor(cursor);
        app.cursor = cursor;
    }
}

// The mouse arrow, or the hand that says "you can click this".
void showHand(App& app, bool hand) {
    showCursor(app, hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
}

// The Reset button: a fresh run from tick 0 with every simulation setting back to its default
// (from Config), and empty live charts. What only changes how you look at it stays: the tab, the
// theme, the realistic look, 2D or 3D and its quality and brightness, the battery bars, the speed
// and pause. The View menu on the map stays open or closed too: ViewSwitch remembers that, not the settings.
// So does the seed you picked: a reset to try other
// settings on the same orders is what makes two saved runs fair to compare. So do the saved runs, and a Run button run that
// is still going: they are what you compare the new run with.
void resetRun(App& app) {
    ff::Settings fresh = startSettings(app.config);
    fresh.tab = app.settings.tab;
    fresh.theme = app.settings.theme;
    fresh.realistic = app.settings.realistic;
    fresh.shift = app.settings.shift;
    fresh.view3d = app.settings.view3d;
    fresh.camera = app.settings.camera;
    fresh.quality = app.settings.quality;
    fresh.brightness = app.settings.brightness;
    fresh.batteryBars = app.settings.batteryBars;
    fresh.speed = app.settings.speed;
    fresh.paused = app.settings.paused;
    fresh.seed = app.settings.seed;
    // The old simulation and its event log are deleted here, when sim is given the new one.
    app.sim = makeSimulation(app.config, fresh, app.maps);
    app.timeline = ff::RunTimeline(configFor(app.config, fresh));
    app.unsimulatedSeconds = 0;
    app.settings = fresh;
}

// The part of the map's area that the 3D view fills: all of it but the legend.
Rectangle viewArea(const App& app, Rectangle mapArea) {
    mapArea.height -= app.renderer->legendHeight(app.sim.map(), mapArea.width);
    return mapArea;
}

// The mouse on the map. Clicking a robot breaks it, clicking a broken one repairs it. In 3D the
// mouse also moves the camera.
void handleMapMouse(App& app, Rectangle mapArea) {
    const Vector2 mouse = ff::mousePosition();
    const bool onMap = !app.panel.isMapListOpen() && CheckCollisionPointRec(mouse, mapArea) &&
                       !app.viewSwitch.covers(mouse, mapArea, app.settings);
    std::optional<int> clicked;
    if (app.settings.in3D()) {
        if (app.view3d) {
            const Rectangle view = viewArea(app, mapArea);
            clicked = app.view3d->handleInput(app.sim, view,
                                              onMap && CheckCollisionPointRec(mouse, view));
        }
    } else if (onMap && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const ff::Agent* robot =
            ff::robotUnder(app.sim, app.renderer->layout(app.sim.map(), mapArea), mouse);
        if (robot != nullptr) {
            clicked = robot->id;
        }
    }
    for (const ff::Agent& robot : app.sim.agents()) {
        if (robot.id == clicked) {
            if (robot.state == ff::AgentState::Broken) {
                app.sim.repairRobot(robot.id);
            } else {
                app.sim.breakRobot(robot.id);
            }
            return;  // that may have changed the list we are walking through
        }
    }
}

// Draws the 3D view. Where the graphics card can't do that, it goes back to 2D and says so.
void draw3D(App& app, float alpha, Rectangle mapArea) {
    try {
        if (!app.view3d) {
            app.view3d = std::make_unique<ff::view3d::View3D>();
        }
        app.view3d->setCamera(app.sim, app.settings.camera);
        // With this much else to do, a slow frame says nothing about 3D.
        const bool busy = app.settings.speed == ff::Config::kMaxSpeed || app.headless;
        app.view3d->draw(app.sim, alpha, app.settings.shift,
                         app.settings.brightness.of(app.settings.shift), app.settings.batteryBars,
                         app.settings.quality, viewArea(app, mapArea), !busy);
        app.viewSwitch.setFailed(false);
    } catch (const std::exception& error) {
        TraceLog(LOG_WARNING, "3D view: %s", error.what());
        app.view3d.reset();
        app.settings.view3d = false;
        app.viewSwitch.setFailed(true);
    }
}

// Starts a fresh run with these settings, on another map or seed.
void startRun(App& app, ff::Settings wanted) {
    // A small map can have room for fewer robots than there are now, and the new simulation
    // would throw (and close the app). So keep only as many as fit; the slider follows. Live,
    // setRobotCount() already stops when the map is full.
    const ff::WarehouseScenario rules;
    const int room = ff::Simulation::roomForRobots(
        app.maps[static_cast<std::size_t>(wanted.mapIndex)], rules);
    wanted.robotCount = std::min(wanted.robotCount, room);
    app.sim = makeSimulation(app.config, wanted, app.maps);
    app.timeline = ff::RunTimeline(configFor(app.config, wanted));  // start counting from zero
    app.unsimulatedSeconds = 0;
    app.settings = wanted;
}

// Runs a map that has no file, with the current settings and seed, and shows it.
void runMap(App& app, const std::string& name, const ff::Map& map) {
    ff::Settings wanted = app.settings;
    wanted.mapIndex = ff::addMap(app.config, app.maps, name, map);
    wanted.tab = ff::Tab::Simulation;
    wanted.paused = false;
    startRun(app, wanted);
}

// Passes on what the user changed.
void applySettings(App& app, ff::Settings wanted) {
    const ff::Settings old = app.settings;
    // A new map or a new seed can't be changed in a running simulation: start a new one.
    if (wanted.mapIndex != old.mapIndex || wanted.seed != old.seed) {
        startRun(app, wanted);
        wanted.robotCount = app.settings.robotCount;  // fewer, if the map is small
    } else {
        if (wanted.robotCount != old.robotCount) {
            app.sim.setRobotCount(wanted.robotCount);
            wanted.robotCount = static_cast<int>(app.sim.agents().size());  // the map may be full
        }
        if (wanted.ordersPerMinute != old.ordersPerMinute) {
            app.sim.setOrdersPerMinute(wanted.ordersPerMinute);
        }
        if (wanted.strategy != old.strategy) {
            app.sim.setStrategy(wanted.strategy);
        }
        if (wanted.pathfinding != old.pathfinding) {
            app.sim.setPathfinding(wanted.pathfinding);
        }
        if (wanted.battery != old.battery) {
            app.sim.setBattery(wanted.battery);
        }
        if (wanted.breakdowns != old.breakdowns) {
            app.sim.setBreakdowns(wanted.breakdowns);
        }
        if (wanted.breakdownsPerHour != old.breakdownsPerHour) {
            app.sim.setStepsBetweenBreakdowns(
                stepsBetweenBreakdowns(app.config, wanted.breakdownsPerHour));
        }
        if (wanted.popularShelves != old.popularShelves) {
            app.sim.setPopularShelves(wanted.popularShelves);
        }
        if (wanted.shelfSkew != old.shelfSkew) {
            app.sim.setShelfSkew(wanted.shelfSkew);
        }
        if (wanted.variableTravel != old.variableTravel) {
            app.sim.setVariableTravel(wanted.variableTravel);
        }
        if (wanted.slowStepPercent != old.slowStepPercent) {
            app.sim.setSlowStepPercent(wanted.slowStepPercent);
        }
        if (wanted.forecasting != old.forecasting) {
            app.sim.setForecasting(wanted.forecasting);
        }
        if (wanted.batching != old.batching) {
            app.sim.setBatching(wanted.batching);
        }
        if (wanted.ordersPerTrip != old.ordersPerTrip) {
            app.sim.setOrdersPerTrip(wanted.ordersPerTrip);
        }
        if (wanted.repairSeconds != old.repairSeconds) {  // seconds at 1x, the sim counts ticks
            app.sim.setRepairTicks(
                static_cast<int>(std::lround(wanted.repairSeconds * app.config.ticksPerSecond)));
        }
    }
    if (wanted.speed != old.speed) {
        // Keep the same part of a tick. The same time at a higher speed would be many ticks,
        // and the robots would jump. (At max speed there is never a part of a tick left.)
        const bool eitherIsMax =
            wanted.speed == ff::Config::kMaxSpeed || old.speed == ff::Config::kMaxSpeed;
        app.unsimulatedSeconds *= eitherIsMax ? 0.0 : static_cast<double>(old.speed) / wanted.speed;
    }
    if (wanted.theme != old.theme || wanted.realistic != old.realistic ||
        wanted.shift != old.shift) {
        app.renderer = ff::makeRenderer(wanted.theme, wanted.realistic, wanted.shift);  // the old one is deleted by unique_ptr
    }
    app.renderer->setBatteryBars(wanted.batteryBars);  // a new renderer needs it too
    app.settings = wanted;
}

// Runs the ticks that fit in this frame, for at most budgetSeconds. Returns alpha: how far we are towards the next tick,
// from 0 to 1, for smooth movement.
float runTicks(App& app, double budgetSeconds) {
    const ff::Config& config = app.config;
    const int speed = app.settings.speed;
    const double started = GetTime();
    // Heavy ticks must not make the window stutter, so a frame stops when its time is up.
    const auto timeIsUp = [&] { return GetTime() - started > budgetSeconds; };

    if (speed == ff::Config::kMaxSpeed) {
        app.unsimulatedSeconds = 0;
        for (int i = 0; !app.settings.paused && i < config.maxTicksPerFrame && !timeIsUp(); ++i) {
            app.sim.step();
        }
        return 1;
    }

    // At 5x a tick lasts a fifth as long, so the same frame time fits 5 times as many ticks.
    // Only the state after the last one gets drawn.
    const double tickSeconds = 1.0 / (config.ticksPerSecond * speed);
    if (!app.settings.paused) {
        app.unsimulatedSeconds +=
            std::min(static_cast<double>(GetFrameTime()), config.maxFrameSeconds);
    }
    while (app.unsimulatedSeconds >= tickSeconds) {
        if (timeIsUp()) {
            app.unsimulatedSeconds = 0;  // can't keep up: run slower rather than fall behind
            break;
        }
        app.sim.step();
        app.unsimulatedSeconds -= tickSeconds;
    }
    return static_cast<float>(app.unsimulatedSeconds / tickSeconds);
}

// The Run buttons: the current settings from the start, on their own simulation, on
// this many seeds. One seed is the seed you picked. Several always start from the config's seed
// (42, 43, ...), so every "10 seeds" card runs the same orders and they can be compared.
void startHeadless(App& app, int seeds) {
    ff::Config config = configFor(app.config, app.settings);
    if (seeds > 1) {
        config.seed = app.config.seed;
    }
    app.headlessError.clear();
    try {
        // emplace() builds the run inside the optional, from these constructor arguments.
        app.headless.emplace(app.maps[static_cast<std::size_t>(app.settings.mapIndex)],
                             [] { return std::make_unique<ff::WarehouseScenario>(); },
                             config, app.config.runCardMinutes, seeds);
    } catch (const std::exception& error) {
        app.headlessError = error.what();
    }
}

// Some ticks of the headless run, if there is one. At the end only its card is kept: reset()
// deletes the run, with its simulation and its event log.
void runHeadlessTicks(App& app, double budgetSeconds) {
    if (!app.headless) {
        return;
    }
    const double started = GetTime();
    while (!app.headless->done() && GetTime() - started < budgetSeconds) {
        app.headless->step();
    }
    if (app.headless->done()) {
        app.saved.add(app.headless->summary());
        app.headless.reset();
    }
}

// Export CSV: the ticked runs, the baseline first. They are finished already, so nothing is run.
void exportTickedRuns(App& app) {
    std::vector<ff::NamedRun> runs;
    for (const ff::SavedRun* run : app.saved.shown()) {
        runs.push_back({run->name, run->summary});
    }
    app.exported = ff::saveCsv(runs);
    app.exportedIds = app.saved.shownIds();
}

// Chooses how big everything is and in how many columns the cards go. Returns the window's size in
// layout pixels. All tabs get the same scale, so the top bar doesn't change when you click one, except
// when the browser is zoomed in so far that a tab without a map would not fit any more.
Vector2 layOut(App& app) {
    const ff::Picture picture = ff::currentPicture();
    if (picture.width <= 0 || picture.height <= 0) {
        return ff::updateScreenScale(picture, 1);
    }
    const ff::WindowSize size{picture.width, picture.height, picture.pixelRatio,
                              picture.usualPixelRatio};
    const ff::UiNeeds needs{static_cast<float>(app.config.topBarHeight), ff::kLegendRoom,
                            app.panel.size(2, app.settings),
                            app.panel.size(3, app.settings)};
    const ff::UiLayout layout = ff::chooseLayout(size, needs, app.columns);
    app.columns = layout.columns;
    float scale = layout.scale;
    if (app.screens.onWelcome()) {
        scale = ff::scaleToFit(scale, size, ff::kWelcomeSize.x, ff::kWelcomeSize.y);
    } else if (app.settings.tab != ff::Tab::Simulation) {
        scale = ff::scaleToFit(scale, size, kSmallestPage.x, kSmallestPage.y);
    }
    return ff::updateScreenScale(picture, scale);
}

// A frame of the welcome screen. The app behind it stands still: no ticks, for the live run or for a
// Run button's, and nothing of it is changed except the theme.
void updateDrawWelcome(App& app, Vector2 window) {
    ff::Settings wanted = app.settings;
    handleKeys(app, wanted);
    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);

    BeginDrawing();
    const ff::Theme& theme = ff::themeFor(app.settings.theme);
    ClearBackground(theme.background);
    ff::beginScaledDrawing();
    const ff::WelcomeClicks clicks = ff::drawWelcome(window, theme, *app.renderer);
    ff::endScaledDrawing();
    EndDrawing();

    applySettings(app, wanted);
    showHand(app, clicks.overButton);
    if (clicks.warehouse || enter) {
        app.screens.openWarehouse();
        showHand(app, false);
    }
}

// One frame: update once, draw once, return. In the browser, the browser calls this itself.
void UpdateDrawFrame(App& app) {
    // The top bar across the whole window. Under it, on the Simulation tab, the map on the left
    // and the cards on the right; on the other tabs one page over the full width.
    // All of it in layout pixels; screen_scale turns those into the screen's real ones.
    // A bigger window has more of them: the map and the charts get the extra room.
    const Vector2 window = layOut(app);
    if (app.screens.onWelcome()) {
        updateDrawWelcome(app, window);
        return;
    }
    const float width = window.x;
    const float height = window.y;
    const float bar = static_cast<float>(app.config.topBarHeight);
    const float usual = app.panel.size(app.columns, app.settings).width;
    const float oneColumn = app.panel.size(1, app.settings).width;
    const float perColumn = app.panel.size(2, app.settings).width - oneColumn;
    const ff::PanelLimits limits = ff::panelLimits(width, oneColumn, usual);
    if (app.settings.tab == ff::Tab::Simulation && !app.screens.helpOpen()) {
        app.divider.handleMouse(app.divider.width(usual, limits), width, height, bar);
    }
    const float panelWidth = app.divider.width(usual, limits);
    const int columns = ff::columnsThatFit(panelWidth, oneColumn, perColumn);
    const bool onDivider = app.settings.tab == ff::Tab::Simulation && !app.screens.helpOpen() &&
                           app.divider.active();
    const Rectangle topBar{0, 0, width, bar};
    const Rectangle mapArea{0, bar, width - panelWidth, height - bar};
    const Rectangle panelArea{width - panelWidth, bar, panelWidth, height - bar};
    const Rectangle page{0, bar, width, height - bar};
    const ff::Tab tab = app.settings.tab;  // this frame's page; a click on a tab counts from the next

    // The slider shows how many robots there really are: a full map takes no more.
    app.settings.robotCount = static_cast<int>(app.sim.agents().size());
    ff::Settings wanted = app.settings;
    // How it was at the start of the frame: an Escape or a click that closes the card does only that.
    const bool underCard = app.screens.helpOpen();
    // Looked at here and used at the end of the frame. EndDrawing() ends raylib's view of this
    // frame's keys, and in the browser a key pressed now is no longer "just pressed" after it.
    const bool resetKey = handleKeys(app, wanted);
    // Until the card itself is drawn. On the divider, the map and the cards don't see the mouse.
    ff::hideMouse(underCard || onDivider);
    if (tab == ff::Tab::Simulation) {
        handleMapMouse(app, mapArea);  // on the other tabs there are no robots to click
    }
    // With a headless run going, the live one may use half of the time for ticks, and the headless
    // one all that is left. So together they don't slow the window down.
    const double budget = app.config.maxTickSecondsPerFrame;
    const double ticksStarted = GetTime();
    const float alpha = runTicks(app, app.headless ? budget / 2 : budget);  // on every tab: the run goes on while you look at charts
    app.timeline.update(app.sim.log(), app.sim.tick());
    runHeadlessTicks(app, budget - (GetTime() - ticksStarted));

    BeginDrawing();
    const ff::Theme& theme = ff::themeFor(app.settings.theme);
    ClearBackground(theme.background);
    if (tab == ff::Tab::Simulation && app.settings.in3D()) {
        draw3D(app, alpha, mapArea);
        wanted.view3d = wanted.view3d && app.settings.view3d;  // it may have failed
    }
    ff::beginScaledDrawing();
    ff::AnalyticsClicks analyticsClicks;
    bool wholeMap = false;
    if (tab == ff::Tab::Simulation) {
        if (app.settings.in3D()) {
            const Rectangle view = viewArea(app, mapArea);
            app.view3d->drawOver(app.sim, view);
            app.fps.draw(view, theme);
            app.renderer->drawLegendStrip(app.sim.map(), {view.x, view.y + view.height, view.width,
                                                          mapArea.height - view.height});
        } else {
            app.renderer->draw(app.sim, alpha, mapArea);
        }
        wholeMap = app.viewSwitch.draw(mapArea, theme, wanted, app.panel.isMapListOpen());
    } else if (tab == ff::Tab::Analytics) {
        ff::HeadlessStatus headless;
        headless.running = app.headless.has_value();
        headless.progress = app.headless ? app.headless->progress() : 0;
        headless.seed = app.headless ? app.headless->current() : 1;
        headless.seeds = app.headless ? app.headless->seeds() : 1;
        headless.manySeeds = app.config.manySeeds;
        // With other runs ticked, "saved ..." would be about something else than what you see.
        if (app.exportedIds == app.saved.shownIds()) {
            headless.exported = app.exported;
        }
        headless.minutes = app.config.runCardMinutes;
        headless.error = app.headlessError;
        analyticsClicks = app.analytics.draw(page, theme, app.config, app.sim, app.timeline,
                                             app.saved, headless);
    }
    const ff::PanelClicks clicks =
        app.panel.draw(topBar, panelArea, theme, wanted, ff::countersOf(app.sim),
                       app.screens.helpOpen(), columns);
    if (tab == ff::Tab::Simulation) {
        app.divider.draw(panelArea, theme);
    }
    std::optional<ff::editor::MapToRun> painted;
    if (tab == ff::Tab::MapEditor) {
        painted = app.editor.draw(app.panel.freeBar(), page, theme, app.settings.robotCount,
                                  underCard);
    }
    ff::hideMouse(false);
    if (app.screens.helpOpen() && app.help.draw(app.panel.helpButton(), window, theme)) {
        app.screens.closeHelp();
    }
    ff::endScaledDrawing();
    EndDrawing();

    if (onDivider) {
        showCursor(app, MOUSE_CURSOR_RESIZE_EW);
    } else {
        showHand(app, clicks.overHome);
    }
    if (clicks.help) {
        app.screens.openHelp();
    }
    if (wholeMap) {
        app.view3d->showWholeMap();
    }
    // Before applySettings, which may start another run.
    if (analyticsClicks.saveRun) {
        app.saved.add(ff::summarizeRun(configFor(app.config, app.settings), app.sim.log(),
                                       app.timeline, app.sim.tick()));
    }
    applySettings(app, wanted);
    if (clicks.home) {
        app.screens.goToWelcome();
        return;
    }
    if (painted) {
        runMap(app, painted->name, painted->map);
        return;
    }
    if (clicks.reset || resetKey) {
        resetRun(app);
        return;  // nothing else this frame belongs to the run that was just thrown away
    }
    if (analyticsClicks.startHeadless) {
        startHeadless(app, 1);
    }
    if (analyticsClicks.startSeeds) {
        startHeadless(app, app.config.manySeeds);
    }
    if (analyticsClicks.exportCsv) {
        exportTickedRuns(app);
    }
    if (analyticsClicks.stopHeadless) {
        app.headless.reset();
    }
    if (clicks.fullScreen) {
        ff::toggleFullScreen();
    }
    if (clicks.rushHour) {
        app.sim.rushHour(app.config.rushHourOrders);
    }
}

}  // namespace

int main() {
    try {
        const ff::Config config;
        // Load the maps before opening a window, so a bad map gives a clear error.
        std::vector<ff::Map> maps;
        for (const ff::MapPreset& preset : config.maps) {
            maps.push_back(ff::loadTextMap(preset.path));
        }

        // Smooth edges on the rounded corners and circles, where the graphics card can.
        unsigned int flags = FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE;
#if !defined(__EMSCRIPTEN__)
        // High DPI: a window with all of the screen's real pixels, not a stretched one.
        // Not in the browser, where screen_scale sizes the canvas itself. There this flag only
        // makes raylib report a smaller screen than the mouse moves on, so clicks land wrong.
        flags |= FLAG_WINDOW_HIGHDPI;
#endif
        ff::askForGraphicsCard();
        SetConfigFlags(flags);
        InitWindow(config.windowWidth, config.windowHeight, "FleetForge");
        ff::removeWindowShadow();
        SetWindowMinSize(config.minWindowWidth, config.minWindowHeight);
        // raylib closes the window on Escape. Here Escape leaves full screen, and pressing it
        // once too often must not throw away the saved runs.
        SetExitKey(KEY_NULL);
        ff::loadFonts();
        {
            // Inside its own braces, so everything in it (a renderer can hold textures) is
            // cleaned up before CloseWindow.
            App app(config, std::move(maps));
#if defined(__EMSCRIPTEN__)
            // In a browser tab a while loop would freeze the page. Instead the browser calls
            // UpdateDrawFrame once per screen refresh. 0 = the screen's own rate; 1 = never
            // return from here, so `app` stays alive. The lambda has no captures, so it
            // converts to the plain C function pointer emscripten wants; `app` reaches it
            // through the void*.
            emscripten_set_main_loop_arg(
                [](void* data) { UpdateDrawFrame(*static_cast<App*>(data)); }, &app, 0, 1);
#else
            SetTargetFPS(config.targetFps);
            while (!WindowShouldClose()) {
                UpdateDrawFrame(app);
                ff::finishFullScreen();
            }
#endif
        }
        ff::unloadFonts();
        CloseWindow();
    } catch (const std::exception& error) {
        std::cerr << "FleetForge: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
