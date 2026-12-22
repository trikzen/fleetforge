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
    double oldestOpenSeconds = 0;   // age of the oldest order still not delivered at the end
    double longestGapSeconds = 0;   // longest time without a delivery (start and end count too)
    bool frozen = false;            // no delivery near the end, though orders were waiting
};

// ticks: how long the run was. frozenAfterSeconds: how long without a delivery, at the end of the
// run, counts as frozen.
RunStats summarize(const EventLog& log, std::uint64_t ticks, double ticksPerSecond,
                   double frozenAfterSeconds);

}  // namespace ff
