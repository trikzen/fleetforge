#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "engine/config.hpp"
#include "engine/event_log.hpp"
#include "engine/map.hpp"
#include "engine/run_stats.hpp"
#include "engine/run_timeline.hpp"
#include "engine/scenario.hpp"
#include "engine/simulation.hpp"

namespace ff {

// The totals of the run on one seed.
struct SeedResult {
    std::uint32_t seed = 0;
    RunStats stats;
    double busyShare = 0;  // robots with an order, 0 to 1
    double jamsPerMinute = 0;
    double msPerTick = 0;  // computing time; the one number that differs every time you run it
};

// A run card: all that is kept of a finished run. The settings, the totals and the curves, but
// not the event log, which is thousands of times bigger. It can also be the average of the same run
// on several seeds, see averageRuns().
struct RunSummary {
    Config config;                // the settings, with the (first) seed, and the map as Config::startMap
    double minutes = 0;           // simulated
    RunStats stats;
    double busyShare = 0;         // robots with an order, 0 to 1
    double jams = 0;
    std::vector<SeedResult> seeds;  // what the totals above are the average of; usually just one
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
    double computeMs_ = 0;  // time spent in Simulation::step()
};

// The average of runs that differ only in their seed: every total, and every point of the curves.
// `frozen` is true if any of them froze. Throws std::invalid_argument if there are none.
RunSummary averageRuns(const std::vector<RunSummary>& runs);

// The same run on several seeds in a row (config.seed, the one after it, ...), done in pieces like
// HeadlessRun. Only one simulation exists at a time; of the others just the summary is left.
class HeadlessSeeds {
public:
    // Every run needs a scenario of its own, so this takes a function that makes one.
    // std::function holds anything you can call: like a function pointer in C, but also lambdas.
    using MakeScenario = std::function<std::unique_ptr<Scenario>()>;

    HeadlessSeeds(Map map, MakeScenario makeScenario, const Config& config, double minutes,
                  int seeds);

    void step();
    bool done() const { return static_cast<int>(finished_.size()) >= seeds_; }
    double progress() const;  // 0 to 1, over all seeds
    int seeds() const { return seeds_; }
    int current() const;      // the seed it is on, counted from 1
    const Config& config() const { return config_; }
    RunSummary summary() const { return averageRuns(finished_); }

private:
    void startNext();

    Map map_;
    MakeScenario makeScenario_;
    Config config_;
    double minutes_;
    int seeds_;
    std::optional<HeadlessRun> run_;
    std::vector<RunSummary> finished_;
};

// HeadlessRun in one go.
RunSummary runHeadless(Map map, std::unique_ptr<Scenario> scenario, const Config& config,
                       double minutes);

}  // namespace ff
