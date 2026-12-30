#pragma once

#include <cstdint>

#include "engine/event_log.hpp"

namespace ff {

// What one run comes down to: the numbers batch mode writes to the CSV, and later the run cards
// (v1.4). Worked out from the event log only, so it works for any run, live or headless.
struct RunStats {
    int created = 0;
    int delivered = 0;
    double deliveriesPerMinute = 0;
    double meanWaitSeconds = 0;     // order created to delivered, over the delivered orders
    double maxWaitSeconds = 0;      // the same, the longest one
    double meanPickupWaitSeconds = 0;  // order created to picked up from its shelf, same orders. The
                                       // rest of meanWaitSeconds it was on a robot
    double ordersPerTrip = 0;       // delivered per visit to a packing station; 1 without batching
    double oldestOpenSeconds = 0;   // age of the oldest order still not delivered at the end
    double longestGapSeconds = 0;   // longest time without a delivery (start and end count too)
    bool frozen = false;            // no delivery near the end, though orders were waiting
};

// Counts trips from the Delivered events: all orders a robot drops off in one tick are one trip, and
// they stand next to each other in the log.
class TripCounter {
public:
    // Returns true if this delivery is the first of a new trip.
    bool countDelivery(const Event& delivered) {
        const bool sameTrip =
            trips_ > 0 && delivered.tick == lastTick_ && delivered.agentId == lastRobot_;
        lastTick_ = delivered.tick;
        lastRobot_ = delivered.agentId;
        trips_ += sameTrip ? 0 : 1;
        return !sameTrip;
    }
    int trips() const { return trips_; }

private:
    int trips_ = 0;
    std::uint64_t lastTick_ = 0;
    int lastRobot_ = -1;
};

// ticks: how long the run was. frozenAfterSeconds: how long without a delivery, at the end of the
// run, counts as frozen.
RunStats summarize(const EventLog& log, std::uint64_t ticks, double ticksPerSecond,
                   double frozenAfterSeconds);

}  // namespace ff
