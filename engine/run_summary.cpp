#include "engine/run_summary.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ff {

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
        sim_.step();
        timeline_.update(sim_.log(), sim_.tick());
    }
}

double HeadlessRun::progress() const {
    return static_cast<double>(sim_.tick()) / static_cast<double>(ticks_);
}

RunSummary HeadlessRun::summary() const {
    return summarizeRun(config_, sim_.log(), timeline_, sim_.tick());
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
