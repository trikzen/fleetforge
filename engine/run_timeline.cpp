#include "engine/run_timeline.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ff {

namespace {

std::uint64_t atLeastOne(double value) {
    return static_cast<std::uint64_t>(std::max(1L, std::lround(value)));
}

}  // namespace

RunTimeline::RunTimeline(const Config& config)
    : ticksPerSecond_(config.ticksPerSecond),
      stepTicks_(atLeastOne(config.timelineStepSeconds * config.ticksPerSecond)),
      stepsPerWindow_(atLeastOne(config.timelineWindowSeconds / config.timelineStepSeconds)),
      stepEnd_(stepTicks_) {}

void RunTimeline::update(const EventLog& log, std::uint64_t tick) {
    const std::vector<Event>& events = log.events();
    for (; nextEvent_ < events.size(); ++nextEvent_) {
        finishTicksBefore(events[nextEvent_].tick);
        count(events[nextEvent_]);
    }
    finishTicksBefore(tick);
}

// Everything before `tick` is final now. `tick` itself isn't: a rush hour you start between two
// ticks is logged at the tick that just ended.
void RunTimeline::finishTicksBefore(std::uint64_t tick) {
    if (tick > countedTick_) {
        // Looked at between ticks, because an order that gets a robot at once is waiting only for
        // a moment inside its tick.
        mostWaiting_ = std::max(mostWaiting_, waiting_);
        countedTick_ = tick;
    }
    while (tick > stepEnd_) {
        finishStep();
    }
}

void RunTimeline::finishStep() {
    window_.push_back(current_);
    if (window_.size() > stepsPerWindow_) {
        window_.pop_front();
    }
    current_ = {};

    Step sum;
    for (const Step& step : window_) {
        sum.created += step.created;
        sum.delivered += step.delivered;
        sum.waitTicks += step.waitTicks;
        sum.jams += step.jams;
    }
    // Early in the run the window is shorter than a minute; the rates allow for that.
    const double windowMinutes =
        static_cast<double>(window_.size() * stepTicks_) / ticksPerSecond_ / 60.0;
    TimelinePoint point;
    point.minute = static_cast<double>(stepEnd_) / ticksPerSecond_ / 60.0;
    point.deliveredPerMinute = sum.delivered / windowMinutes;
    point.ordersPerMinute = sum.created / windowMinutes;
    point.waitSeconds =
        sum.delivered > 0 ? static_cast<double>(sum.waitTicks) / ticksPerSecond_ / sum.delivered
                          : std::numeric_limits<double>::quiet_NaN();
    point.jams = sum.jams;
    points_.push_back(point);
    stepEnd_ += stepTicks_;
}

void RunTimeline::count(const Event& event) {
    switch (event.type) {
        case EventType::RushHour:
            rushOrdersToCome_ = static_cast<int>(event.value);
            rushHours_.push_back(static_cast<double>(event.tick) / ticksPerSecond_ / 60.0);
            break;
        case EventType::OrderCreated:
            openSince_[event.orderId] = event.tick;
            ++waiting_;
            if (rushOrdersToCome_ > 0) {
                --rushOrdersToCome_;
            } else {
                ++current_.created;
            }
            break;
        case EventType::OrderAssigned:
            --waiting_;
            break;
        case EventType::OrderReleased:
            ++waiting_;
            break;
        case EventType::Delivered: {
            const auto it = openSince_.find(event.orderId);
            if (it == openSince_.end()) {
                break;  // can't happen; ignored rather than counted wrong
            }
            const std::uint64_t wait = event.tick - it->second;
            openSince_.erase(it);
            ++current_.delivered;
            current_.waitTicks += wait;
            longestWaitTicks_ = std::max(longestWaitTicks_, wait);
            break;
        }
        case EventType::RobotJammed:
            ++jams_;
            ++current_.jams;
            break;
        default:
            break;  // the other events don't change these numbers
    }
}

}  // namespace ff
