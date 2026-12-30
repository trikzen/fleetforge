#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ff {

// Who gets which order, in the order of the buttons in the control panel.
enum class StrategyKind { NearestRobot, Auction, GlobalAuction };
constexpr std::array kAllStrategies = {StrategyKind::NearestRobot, StrategyKind::Auction,
                                       StrategyKind::GlobalAuction};

// How robots find their way. PlainAStar: each robot plans alone, and the yield rule decides who
// gives way when they meet. Cooperative: the whole fleet plans together, ahead of time.
enum class PathfindingKind { PlainAStar, Cooperative };

// The colours of the app, in the order of the buttons.
enum class ThemeKind { Light, Dark };
constexpr std::array kAllThemes = {ThemeKind::Light, ThemeKind::Dark};

// The time of day in the realistic warehouse. Apart from the theme, so a dark app can show a
// warehouse by day.
enum class Shift { Day, Night };
constexpr std::array kAllShifts = {Shift::Day, Shift::Night};

struct MapPreset {
    std::string name;  // shown in the control panel
    std::string path;  // relative to where you run the app
};

// Every setting lives here, so there are no magic numbers in the code.
struct Config {
    // Simulation
    std::uint32_t seed = 42;       // one seed for all randomness: same seed, same run
    int robotCount = 10;
    double ordersPerMinute = 50;   // in simulated minutes
    StrategyKind strategy = StrategyKind::Auction;  // who gets each order; S key switches
    double congestionPenalty = 2;  // auctions: extra cost (in steps) per robot met on the route
    double waitingBonus = 0.1;     // global auction: each tick waited makes an order this cheaper
    int ordersOffered = 60;        // strategies only see this many waiting orders, the oldest
    PathfindingKind pathfinding = PathfindingKind::Cooperative;  // P key switches
    // Cooperative A*
    int planWindowTicks = 16;      // robots reserve their cells this many ticks ahead
    int planAttempts = 3;          // planning orders to try before robots just push through
    // Plain A* with the yield rule
    int replanAfterBlockedTicks = 3;  // a stuck robot looks for a way round other robots
    int shakeAfterBlockedTicks = 20;  // stuck this long: take one random step and plan again
    // Battery
    bool battery = false;          // robots drain and must recharge; B key switches
    int batterySteps = 400;        // a full battery lasts this many steps
    int lowBatterySteps = 120;     // below this: no new orders, go and charge. Must be enough to
                                   // finish an order across the whole map and reach a station.
    int crawlTicks = 4;            // a robot that ran empty only moves once every 4 ticks
    int chargePerTick = 3;         // steps gained per tick of charging
    // Batch orders (v1.7)
    bool batching = false;         // robots fetch several orders per trip; O key switches
    int ordersPerTrip = 3;         // at most this many, with batching on
    // Popular shelves (v1.3)
    bool popularShelves = false;   // a few shelves get most orders; H key switches
    double shelfSkew = 1.0;        // 0 = every shelf as likely; higher = more lopsided
    // Variable travel times (v1.3)
    bool variableTravel = false;   // some steps take longer, at random; V key switches
    int slowStepPercent = 10;      // chance that a step is a slow one
    int slowStepTicks = 2;         // a slow step holds the robot this many extra ticks
    // Forecasting (v1.3)
    bool forecasting = false;      // idle robots wait next to the busiest shelves; F key switches
    double forecastWindowSeconds = 30;   // orders are counted per shelf over this long
    double forecastProcessNoise = 0.05;  // how much a shelf's demand may drift per window
                                         // ((orders per minute)^2): higher follows changes faster
    double forecastCountNoise = 2.0;     // how noisy one window's count is, same units
    double forecastStartVariance = 100;  // no idea yet at the start: the first counts win
    // Stress test (v1.3)
    double stressWarmupSeconds = 30;   // after adding robots, let traffic settle first
    double stressMeasureSeconds = 120; // then count deliveries for this long
    int stressRobotStep = 2;           // robots added per round
    int stressPatience = 2;            // rounds in a row without a new best before it stops
    double stressMinGain = 0.01;       // a round must beat the best by 1% to count as better
    int stressMaxRobots = 60;          // stops here at the latest
    int stressOrdersPerRobot = 2;      // while it runs, at least this many orders wait per robot
    // Breakdowns
    bool breakdowns = false;       // robots break down at random while driving; K key switches
    int stepsBetweenBreakdowns = 2000;  // on average, per robot
    int repairTicks = 150;         // how long a repair takes (30 s at 1x), also for robots you break yourself
    double ticksPerSecond = 5;     // simulation speed at 1x, independent of frame rate

    // Stats and batch mode
    double batchMinutes = 20;      // simulated minutes per batch run, unless --minutes says
    int jamTicks = 3;              // a robot that waits this many ticks in a row counts as a jam
    double timelineStepSeconds = 10;    // the charts get a new point this often (simulated time)
    double timelineWindowSeconds = 60;  // and each point covers this long: the last minute
    double recentMinutes = 5;           // what "Last 5 min" on the Analytics tab shows
    double runCardMinutes = 20;         // simulated minutes for the Run button there
    int manySeeds = 10;                 // and how many seeds its Run 10 seeds button runs,
    int exportSeeds = 30;               // and its Export CSV button
    int maxSavedRuns = 8;               // run cards kept at once: as many as fit in the list
    double frozenAfterSeconds = 300;  // no delivery this long at the end, orders waiting: frozen

    // App: what the control panel offers
    // A vector, because the app can add maps while it runs (apps/app/map_list).
    std::vector<MapPreset> maps = {{"Small shop", "maps/small_shop.txt"},
                                   {"Big warehouse", "maps/big_warehouse.txt"},
                                   {"Narrow aisle", "maps/narrow_aisle.txt"}};
    int maxAddedMaps = 5;          // of those, the newest this many are kept
    int startMap = 1;              // index in maps
    static constexpr int kMaxSpeed = 0;  // special speed: as many ticks as the computer manages
    std::array<int, 4> speeds = {1, 5, 20, kMaxSpeed};  // keys 1 to 4 pick one of these
    int maxSliderSpeed = 50;       // the speed slider goes from 1x to this, then to max speed
    int maxTicksPerFrame = 100;    // limit for max speed, so the event log can't fill the memory
    int maxRobots = 30;            // top of the robots slider
    int maxOrdersPerMinute = 300;  // top of the order rate slider
    int orderRateStep = 5;         // the order rate slider moves in steps of this
    int minOrdersPerTrip = 2;      // the orders per trip slider: 1 would be the same as batching off
    int maxOrdersPerTrip = 4;
    int maxRepairSeconds = 120;    // top of the repair time slider (it starts at 5 s)
    int repairSecondsStep = 5;
    int maxBreakdownsPerHour = 120;  // top of the breakdown slider: per robot, per hour of driving
    double maxShelfSkew = 2.0;     // top of the skew slider
    double shelfSkewStep = 0.1;
    int maxSlowStepPercent = 50;   // top of the slow steps slider
    int slowStepPercentStep = 5;
    int rushHourOrders = 100;
    int maxSeedDigits = 9;         // the seed box: 9 digits always fit in the 32-bit seed
    std::uint32_t maxRandomSeed = 999999;  // the Random button picks from 1 to this

    // Window
    int windowWidth = 1360;        // the size it opens with, and the smallest layout: in a smaller
    int windowHeight = 880;        // window everything is drawn smaller, in a bigger one the map grows
    int minWindowWidth = 680;      // it can't be dragged smaller than this
    int minWindowHeight = 440;
    int topBarHeight = 60;         // pause, speed and the live counters, across the window
    int panelWidth = 620;          // the two columns of cards on the right; the map gets the rest
    ThemeKind theme = ThemeKind::Dark;
    bool realistic = true;         // racks with boxes on the map, not plain squares; L key switches
    Shift shift = Shift::Day;      // and then: with the lights on or off; N key switches
    bool view3d = false;           // and from above or in 3D; M key switches
    int dayBrightness = 25;        // of the 3D view, 0 to 100%: the slider in the View menu
    int nightBrightness = 25;
    int targetFps = 60;
    double maxFrameSeconds = 0.25; // longest pause the simulation tries to catch up on
    double maxTickSecondsPerFrame = 0.012;  // time a frame may spend on ticks, so it stays smooth
};

}  // namespace ff
