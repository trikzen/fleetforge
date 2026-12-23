#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "engine/config.hpp"
#include "engine/event_log.hpp"
#include "engine/map.hpp"
#include "engine/run_stats.hpp"
#include "engine/run_timeline.hpp"
#include "engine/scenario.hpp"
#include "engine/simulation.hpp"

namespace ff {

// A run card: all that is kept of a finished run. The settings, the totals and the curves, but
// not the event log, which is thousands of times bigger.
struct RunSummary {
    Config config;                // the settings, with the seed, and the map as Config::startMap
    double minutes = 0;           // simulated
    RunStats stats;
    double busyShare = 0;         // robots with an order, 0 to 1
    int jams = 0;
    bool changedDuringRun = false;  // see RunTimeline; never true for a headless run
    std::vector<TimelinePoint> points;
    std::vector<double> rushHours;
};

// The card of a run that was watched live, or of a headless one. `timeline` has to be up to date.
RunSummary summarizeRun(const Config& config, const EventLog& log, const RunTimeline& timeline,
                        std::uint64_t ticks);

// A run nobody watches, done in pieces: the app does a few ticks per frame, so the window (or
// the browser page) never freezes. When it is destroyed, its simulation and log go with it.
class HeadlessRun {
public:
    // Throws std::runtime_error if the map can't hold the robots, like Simulation.
    HeadlessRun(Map map, std::unique_ptr<Scenario> scenario, const Config& config, double minutes);

    void step();  // one tick; does nothing once done()
    bool done() const { return sim_.tick() >= ticks_; }
    double progress() const;  // 0 to 1
    RunSummary summary() const;

private:
    Config config_;
    Simulation sim_;
    RunTimeline timeline_;
    std::uint64_t ticks_;
};

// The same in one go.
RunSummary runHeadless(Map map, std::unique_ptr<Scenario> scenario, const Config& config,
                       double minutes);

}  // namespace ff
