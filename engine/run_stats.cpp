#include "engine/run_stats.hpp"

#include <algorithm>
#include <unordered_map>

namespace ff {

RunStats summarize(const EventLog& log, std::uint64_t ticks, double ticksPerSecond,
                   double frozenAfterSeconds) {
    RunStats stats;
    // An order's id → the tick it was created; taken out again when it is delivered, so what is
    // left at the end are the open orders.
    std::unordered_map<int, std::uint64_t> openSince;
    std::uint64_t totalWaitTicks = 0;
    std::uint64_t maxWaitTicks = 0;
    std::uint64_t lastDelivery = 0;  // the start of the run counts as one, for the gaps
    std::uint64_t longestGap = 0;

    for (const Event& e : log.events()) {
        if (e.type == EventType::OrderCreated) {
            ++stats.created;
            openSince[e.orderId] = e.tick;
        } else if (e.type == EventType::Delivered) {
            const auto it = openSince.find(e.orderId);
            if (it == openSince.end()) {
                continue;  // can't happen; ignored rather than counted wrong
            }
            const std::uint64_t wait = e.tick - it->second;
            openSince.erase(it);
            ++stats.delivered;
            totalWaitTicks += wait;
            maxWaitTicks = std::max(maxWaitTicks, wait);
            longestGap = std::max(longestGap, e.tick - lastDelivery);
            lastDelivery = e.tick;
        }
    }
    const std::uint64_t gapAtEnd = ticks - std::min(ticks, lastDelivery);
    longestGap = std::max(longestGap, gapAtEnd);

    std::uint64_t oldest = 0;
    for (const auto& [id, created] : openSince) {  // structured binding: the pair's two halves
        oldest = std::max(oldest, ticks - std::min(ticks, created));
    }

    const auto seconds = [ticksPerSecond](std::uint64_t t) {
        return static_cast<double>(t) / ticksPerSecond;
    };
    const double minutes = seconds(ticks) / 60.0;
    stats.deliveriesPerMinute = minutes > 0 ? stats.delivered / minutes : 0;
    stats.meanWaitSeconds =
        stats.delivered > 0 ? seconds(totalWaitTicks) / stats.delivered : 0;
    stats.maxWaitSeconds = seconds(maxWaitTicks);
    stats.oldestOpenSeconds = seconds(oldest);
    stats.longestGapSeconds = seconds(longestGap);
    stats.frozen = !openSince.empty() && seconds(gapAtEnd) >= frozenAfterSeconds;
    return stats;
}

}  // namespace ff
