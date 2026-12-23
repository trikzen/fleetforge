#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/config.hpp"
#include "engine/event_log.hpp"

namespace ff {

// One point on the charts. Every number is about the last minute before it (or the run so far,
// if that is shorter).
struct TimelinePoint {
    double minute = 0;              // simulated minutes since the start of the run
    double deliveredPerMinute = 0;
    double ordersPerMinute = 0;     // orders coming in; a rush hour's extra ones don't count
    double waitSeconds = 0;         // order created to delivered, on average. NaN ("not a
                                    // number") if nothing was delivered: the line has a gap
    int jams = 0;
    int newJams = 0;                // only since the point before this one
    double busyRobots = 0;          // with an order, on average
    double robots = 0;              // the whole fleet, on average
};

// How many orders each shelf got. The key is the shelf's (x, y).
using ShelfOrders = std::map<std::pair<int, int>, int>;

// Follows a run for the charts. The event log only grows, and at max speed by a lot, so instead
// of reading all of it for every frame this keeps running totals: update() reads only the events
// that are new since last time. Knows nothing about drawing.
class RunTimeline {
public:
    explicit RunTimeline(const Config& config);

    // Call after stepping the simulation. tick: how far the run is.
    void update(const EventLog& log, std::uint64_t tick);

    // Oldest first, one every Config::timelineStepSeconds.
    const std::vector<TimelinePoint>& points() const { return points_; }
    // When the rush hours were, in minutes.
    const std::vector<double>& rushHours() const { return rushHours_; }

    // Over the whole run
    double longestWaitSeconds() const { return longestWaitTicks_ / ticksPerSecond_; }
    int jams() const { return jams_; }
    int mostWaiting() const { return mostWaiting_; }  // orders without a robot, at one time
    double busyShare() const;  // robots with an order, 0 to 1
    // Was a setting changed, or a robot broken by hand, after the run had started? Then the
    // settings at the end don't describe all of it.
    bool changedDuringRun() const { return changedDuringRun_; }

    const ShelfOrders& shelfOrders() const { return shelfOrders_; }
    ShelfOrders recentShelfOrders() const;  // the last Config::recentMinutes only

private:
    // What happened in one step of the timeline (10 seconds).
    struct Step {
        int created = 0;
        int delivered = 0;
        std::uint64_t waitTicks = 0;  // all delivered orders together
        int jams = 0;
        std::uint64_t busyTicks = 0;   // one per tick for every robot with an order
        std::uint64_t robotTicks = 0;  // one per tick for every robot
    };
    void finishTicksBefore(std::uint64_t tick);
    void finishStep();
    void count(const Event& event);

    double ticksPerSecond_;
    std::uint64_t stepTicks_;
    std::size_t stepsPerWindow_;

    std::size_t nextEvent_ = 0;    // index in the log of the first event not read yet
    std::uint64_t stepEnd_;        // last tick of the current step
    Step current_;
    std::deque<Step> window_;      // the finished steps of the last minute
    std::vector<TimelinePoint> points_;
    std::vector<double> rushHours_;

    std::unordered_map<int, std::uint64_t> openSince_;  // order id → tick it was created
    int rushOrdersToCome_ = 0;     // the next so many OrderCreated events belong to a rush hour
    std::uint64_t nextTick_ = 0;   // the first tick that isn't final yet
    int robots_;
    int busy_ = 0;
    std::uint64_t busyTicks_ = 0;  // as in Step, for the whole run
    std::uint64_t robotTicks_ = 0;
    bool changedDuringRun_ = false;
    std::uint64_t recentTicks_;
    ShelfOrders shelfOrders_;
    std::deque<std::pair<std::uint64_t, GridPos>> recentOrders_;  // tick and shelf, oldest first
    int waiting_ = 0;
    int mostWaiting_ = 0;
    std::uint64_t longestWaitTicks_ = 0;
    int jams_ = 0;
};

}  // namespace ff
