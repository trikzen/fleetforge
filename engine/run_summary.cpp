#include "engine/run_summary.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <utility>

namespace ff {

namespace {

// The average of one number of each item. NaN ("nothing delivered") is left out; if there is
// nothing else, the average is NaN too. `number` is a lambda or a pointer to a member.
template <typename Item, typename Number>
double average(const std::vector<Item>& items, Number number) {
    double sum = 0;
    int count = 0;
    for (const Item& item : items) {
        const double value = static_cast<double>(std::invoke(number, item));
        if (!std::isnan(value)) {
            sum += value;
            ++count;
        }
    }
    return count > 0 ? sum / count : std::nan("");
}

int rounded(double value) { return static_cast<int>(std::lround(value)); }

RunStats averageStats(const std::vector<RunStats>& runs) {
    RunStats mean;
    mean.created = rounded(average(runs, &RunStats::created));
    mean.delivered = rounded(average(runs, &RunStats::delivered));
    mean.deliveriesPerMinute = average(runs, &RunStats::deliveriesPerMinute);
    mean.meanWaitSeconds = average(runs, &RunStats::meanWaitSeconds);
    mean.meanPickupWaitSeconds = average(runs, &RunStats::meanPickupWaitSeconds);
    mean.ordersPerTrip = average(runs, &RunStats::ordersPerTrip);
    mean.maxWaitSeconds = average(runs, &RunStats::maxWaitSeconds);
    mean.oldestOpenSeconds = average(runs, &RunStats::oldestOpenSeconds);
    mean.longestGapSeconds = average(runs, &RunStats::longestGapSeconds);
    mean.frozen = std::any_of(runs.begin(), runs.end(), [](const RunStats& r) { return r.frozen; });
    return mean;
}

TimelinePoint averagePoint(const std::vector<TimelinePoint>& points) {
    TimelinePoint mean;
    mean.minute = points.front().minute;  // the same for all of them
    mean.deliveredPerMinute = average(points, &TimelinePoint::deliveredPerMinute);
    mean.ordersPerMinute = average(points, &TimelinePoint::ordersPerMinute);
    mean.waitSeconds = average(points, &TimelinePoint::waitSeconds);
    mean.pickupWaitSeconds = average(points, &TimelinePoint::pickupWaitSeconds);
    mean.ordersPerTrip = average(points, &TimelinePoint::ordersPerTrip);
    mean.jams = rounded(average(points, &TimelinePoint::jams));
    mean.newJams = rounded(average(points, &TimelinePoint::newJams));
    mean.busyRobots = average(points, &TimelinePoint::busyRobots);
    mean.robots = average(points, &TimelinePoint::robots);
    return mean;
}

}  // namespace

RunSummary summarizeRun(const Config& config, const EventLog& log, const RunTimeline& timeline,
                        std::uint64_t ticks) {
    RunSummary summary;
    summary.config = config;
    summary.minutes = static_cast<double>(ticks) / config.ticksPerSecond / 60.0;
    summary.stats = summarize(log, ticks, config.ticksPerSecond, config.frozenAfterSeconds);
    summary.busyShare = timeline.busyShare();
    summary.jams = timeline.jams();
    summary.changedDuringRun = timeline.changedDuringRun();
    summary.points = timeline.points();
    summary.rushHours = timeline.rushHours();
    summary.seeds = {{config.seed, summary.stats, summary.busyShare,
                      summary.minutes > 0 ? summary.jams / summary.minutes : 0, 0}};
    return summary;
}

HeadlessRun::HeadlessRun(Map map, std::unique_ptr<Scenario> scenario, const Config& config,
                         double minutes)
    : config_(config),
      sim_(std::move(map), std::move(scenario), config),
      timeline_(config),
      ticks_(static_cast<std::uint64_t>(
          std::max(1L, std::lround(minutes * 60 * config.ticksPerSecond)))) {}

void HeadlessRun::step() {
    if (!done()) {
        const auto started = std::chrono::steady_clock::now();
        sim_.step();
        const std::chrono::duration<double, std::milli> took =
            std::chrono::steady_clock::now() - started;
        computeMs_ += took.count();
        timeline_.update(sim_.log(), sim_.tick());
    }
}

double HeadlessRun::progress() const {
    return static_cast<double>(sim_.tick()) / static_cast<double>(ticks_);
}

RunSummary HeadlessRun::summary() const {
    RunSummary summary = summarizeRun(config_, sim_.log(), timeline_, sim_.tick());
    summary.seeds.front().msPerTick =
        sim_.tick() > 0 ? computeMs_ / static_cast<double>(sim_.tick()) : 0;
    return summary;
}

RunSummary averageRuns(const std::vector<RunSummary>& runs) {
    if (runs.empty()) {
        throw std::invalid_argument("no runs to average");
    }
    RunSummary mean = runs.front();  // the settings and the length are the same for all
    if (runs.size() == 1) {
        return mean;
    }
    mean.seeds.clear();
    std::vector<RunStats> stats;
    std::size_t points = runs.front().points.size();
    for (const RunSummary& run : runs) {
        mean.seeds.insert(mean.seeds.end(), run.seeds.begin(), run.seeds.end());
        stats.push_back(run.stats);
        points = std::min(points, run.points.size());
    }
    mean.stats = averageStats(stats);
    mean.busyShare = average(runs, &RunSummary::busyShare);
    mean.jams = average(runs, &RunSummary::jams);
    mean.points.clear();
    for (std::size_t i = 0; i < points; ++i) {
        std::vector<TimelinePoint> sameMinute;
        for (const RunSummary& run : runs) {
            sameMinute.push_back(run.points[i]);
        }
        mean.points.push_back(averagePoint(sameMinute));
    }
    return mean;
}

HeadlessSeeds::HeadlessSeeds(Map map, MakeScenario makeScenario, const Config& config,
                             double minutes, int seeds)
    : map_(std::move(map)),
      makeScenario_(std::move(makeScenario)),
      config_(config),
      minutes_(minutes),
      seeds_(std::max(1, seeds)) {
    startNext();
}

void HeadlessSeeds::startNext() {
    Config config = config_;
    config.seed += static_cast<std::uint32_t>(finished_.size());
    run_.emplace(map_, makeScenario_(), config, minutes_);  // deletes the run before it, if any
}

void HeadlessSeeds::step() {
    if (done()) {
        return;
    }
    run_->step();
    if (run_->done()) {
        finished_.push_back(run_->summary());
        if (done()) {
            run_.reset();
        } else {
            startNext();
        }
    }
}

double HeadlessSeeds::progress() const {
    return (static_cast<double>(finished_.size()) + (run_ ? run_->progress() : 0)) / seeds_;
}

int HeadlessSeeds::current() const {
    return std::min(static_cast<int>(finished_.size()) + 1, seeds_);
}

RunSummary runHeadless(Map map, std::unique_ptr<Scenario> scenario, const Config& config,
                       double minutes) {
    HeadlessRun run(std::move(map), std::move(scenario), config, minutes);
    while (!run.done()) {
        run.step();
    }
    return run.summary();
}

}  // namespace ff
