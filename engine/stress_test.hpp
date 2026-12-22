#pragma once

#include <cstdint>

namespace ff {

// Where the stress test is (see engine/stress_test.cpp). Only read from outside; the
// simulation runs it.
struct StressTest {
    enum class Phase { Off, WarmingUp, Measuring, Done };
    Phase phase = Phase::Off;
    std::uint64_t phaseEnds = 0;  // tick
    int deliveredAtStart = 0;     // the delivery count when this round's measuring began
    int rounds = 0;               // rounds measured so far
    int roundsWithoutGain = 0;
    double lastRate = 0;          // deliveries per minute in the last round measured
    int bestRobots = 0;           // the peak so far: this many robots...
    double bestRate = 0;          // ...delivered this many per minute

    bool running() const { return phase == Phase::WarmingUp || phase == Phase::Measuring; }
};

}  // namespace ff
