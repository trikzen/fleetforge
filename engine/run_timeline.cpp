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
      stepEnd_(stepTicks_),
      robots_(config.robotCount),
      recentTicks_(atLeastOne(config.recentMinutes * 60 * config.ticksPerSecond)) {}

double RunTimeline::busyShare() const {
    return robotTicks_ > 0 ? static_cast<double>(busyTicks_) / static_cast<double>(robotTicks_) : 0;
}

ShelfOrders RunTimeline::recentShelfOrders() const {
    ShelfOrders orders;
    for (const auto& [tick, shelf] : recentOrders_) {
        ++orders[{shelf.x, shelf.y}];  // [] on a map adds a 0 first if the key is new
    }
    return orders;
}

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
    if (tick <= nextTick_) {
        return;
    }
    // Looked at between ticks, because an order that gets a robot at once is waiting only for a
    // moment inside its tick.
    mostWaiting_ = std::max(mostWaiting_, waiting_);
    while (nextTick_ < tick) {
        // Nothing happened from nextTick_ up to here, so every one of these ticks ended with the
        // same robots busy. Tick 0 is the moment before the start and doesn't count.
        const std::uint64_t last = std::min(tick - 1, stepEnd_);
        const std::uint64_t ticks = last + 1 - std::max<std::uint64_t>(nextTick_, 1);
        current_.busyTicks += ticks * static_cast<std::uint64_t>(busy_);
        current_.robotTicks += ticks * static_cast<std::uint64_t>(robots_);
        nextTick_ = last + 1;
        if (last == stepEnd_) {
            finishStep();
        }
    }
}

void RunTimeline::finishStep() {
    busyTicks_ += current_.busyTicks;
    robotTicks_ += current_.robotTicks;
    const int newJams = current_.jams;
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
        sum.pickupWaitTicks += step.pickupWaitTicks;
        sum.trips += step.trips;
        sum.jams += step.jams;
        sum.busyTicks += step.busyTicks;
        sum.robotTicks += step.robotTicks;
    }
    // Early in the run the window is shorter than a minute; the rates allow for that.
    const double windowTicks = static_cast<double>(window_.size() * stepTicks_);
    const double windowMinutes = windowTicks / ticksPerSecond_ / 60.0;
    TimelinePoint point;
    point.minute = static_cast<double>(stepEnd_) / ticksPerSecond_ / 60.0;
    point.deliveredPerMinute = sum.delivered / windowMinutes;
    point.ordersPerMinute = sum.created / windowMinutes;
    constexpr double kNone = std::numeric_limits<double>::quiet_NaN();
    const auto perOrder = [&](std::uint64_t ticks) {
        return sum.delivered > 0 ? static_cast<double>(ticks) / ticksPerSecond_ / sum.delivered
                                 : kNone;
    };
    point.waitSeconds = perOrder(sum.waitTicks);
    point.pickupWaitSeconds = perOrder(sum.pickupWaitTicks);
    point.ordersPerTrip =
        sum.trips > 0 ? static_cast<double>(sum.delivered) / sum.trips : kNone;
    point.jams = sum.jams;
    point.newJams = newJams;
    point.busyRobots = static_cast<double>(sum.busyTicks) / windowTicks;
    point.robots = static_cast<double>(sum.robotTicks) / windowTicks;
    points_.push_back(point);
    while (!recentOrders_.empty() && recentOrders_.front().first + recentTicks_ <= stepEnd_) {
        recentOrders_.pop_front();
    }
    stepEnd_ += stepTicks_;
}

// A robot is busy as long as it has an order, however many.
void RunTimeline::giveOrder(int robot) {
    busy_ += ++ordersOf_[robot] == 1 ? 1 : 0;
}

void RunTimeline::takeOrder(int robot) {
    busy_ -= --ordersOf_[robot] == 0 ? 1 : 0;
}

void RunTimeline::count(const Event& event) {
    switch (event.type) {
        case EventType::RushHour:
            rushOrdersToCome_ = static_cast<int>(event.value);
            rushHours_.push_back(static_cast<double>(event.tick) / ticksPerSecond_ / 60.0);
            break;
        case EventType::OrderCreated:
            open_[event.orderId] = {event.tick, event.tick};
            ++waiting_;
            ++shelfOrders_[{event.where.x, event.where.y}];
            recentOrders_.emplace_back(event.tick, event.where);
            if (rushOrdersToCome_ > 0) {
                --rushOrdersToCome_;
            } else {
                ++current_.created;
            }
            break;
        case EventType::OrderAssigned:
            --waiting_;
            giveOrder(event.agentId);
            break;
        case EventType::PickedUp:
            open_[event.orderId].pickedUp = event.tick;
            break;
        case EventType::OrderReleased:
            ++waiting_;
            takeOrder(event.agentId);
            break;
        case EventType::RobotAdded:
        case EventType::RobotRemoved:
            robots_ += event.type == EventType::RobotAdded ? 1 : -1;
            changedDuringRun_ |= event.tick > 0;
            break;
        case EventType::RobotBroken:
            changedDuringRun_ |= event.value == 0;  // 1 = at random, which is part of the setup
            break;
        case EventType::StrategyChanged:
        case EventType::PathfindingChanged:
        case EventType::OrderRateChanged:
        case EventType::BatterySwitched:
        case EventType::BreakdownsSwitched:
        case EventType::RepairTimeChanged:
        case EventType::BreakdownRateChanged:
        case EventType::PopularShelvesSwitched:
        case EventType::ShelfSkewChanged:
        case EventType::TravelTimesSwitched:
        case EventType::SlowStepChanged:
        case EventType::ForecastingSwitched:
        case EventType::BatchingSwitched:
        case EventType::OrdersPerTripChanged:
            changedDuringRun_ |= event.tick > 0;
            break;
        case EventType::Delivered: {
            const auto it = open_.find(event.orderId);
            if (it == open_.end()) {
                break;  // can't happen; ignored rather than counted wrong
            }
            const std::uint64_t wait = event.tick - it->second.created;
            current_.pickupWaitTicks += it->second.pickedUp - it->second.created;
            open_.erase(it);
            takeOrder(event.agentId);
            current_.trips += trips_.countDelivery(event) ? 1 : 0;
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
