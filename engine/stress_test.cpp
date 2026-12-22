// The stress test: how many robots can this warehouse use? It measures deliveries per minute,
// adds a few robots, measures again, and so on, until more robots stop helping: the aisles are
// full, and every new robot is mostly in the others' way. Then it goes back to the robot count
// that delivered the most, and shows it.
//
// It measures what the fleet can do, not what the customers ask for: while it runs, it tops up
// the queue so there are always `stressOrdersPerRobot` orders waiting per robot. Without that,
// the robots would run out of work, and the count would only show the order rate (or, worse,
// a queue left over from the first rounds being cleared, which looks like a peak and isn't).
//
// Each round: `stressWarmupSeconds` for the new robots to spread out (not counted), then
// `stressMeasureSeconds` of counting deliveries. A round only counts as better if it beats the
// best by `stressMinGain` (1%), so luck can't keep it going. It stops after `stressPatience` rounds
// in a row without a new best, at `stressMaxRobots`, or when the map is full.
//
// It is a button, not a setting: nothing happens until you press it, so runs without it are
// exactly as before. It draws no random numbers itself; the new robots get their start cells
// like any robot added with the slider. Member functions of Simulation.
#include <algorithm>

#include "engine/simulation.hpp"

namespace ff {

namespace {
std::uint64_t ticksFor(double seconds, double ticksPerSecond) {
    return static_cast<std::uint64_t>(seconds * ticksPerSecond + 0.5);
}
}  // namespace

void Simulation::startStressTest() {
    stress_ = StressTest{};  // a fresh one, every field back to its default
    stress_.phase = StressTest::Phase::WarmingUp;
    stress_.phaseEnds = tick_ + ticksFor(config_.stressWarmupSeconds, config_.ticksPerSecond);
    stress_.bestRobots = static_cast<int>(agents_.size());  // if no round delivers anything
    record(EventType::StressTestStarted, nullptr, -1, {}, static_cast<double>(agents_.size()));
}

void Simulation::stopStressTest() { stress_.phase = StressTest::Phase::Off; }

// Once per tick, after everything else.
void Simulation::updateStressTest() {
    if (!stress_.running()) {
        return;
    }
    // Plenty of work for everybody, on shelves picked like any order's.
    const auto waiting = std::count_if(orders_.begin(), orders_.end(), [](const Order& o) {
        return o.status == OrderStatus::Waiting;
    });
    const auto wanted = static_cast<long>(config_.stressOrdersPerRobot) *
                        static_cast<long>(agents_.size());
    for (auto i = waiting; i < wanted; ++i) {
        createOrder(randomShelf());
    }
    if (tick_ < stress_.phaseEnds) {
        return;
    }
    if (stress_.phase == StressTest::Phase::WarmingUp) {
        stress_.phase = StressTest::Phase::Measuring;
        stress_.deliveredAtStart = ordersDelivered_;
        stress_.phaseEnds = tick_ + ticksFor(config_.stressMeasureSeconds, config_.ticksPerSecond);
        return;
    }

    // A round is over.
    const int robots = static_cast<int>(agents_.size());
    const double minutes = config_.stressMeasureSeconds / 60.0;
    stress_.lastRate = (ordersDelivered_ - stress_.deliveredAtStart) / minutes;
    ++stress_.rounds;
    record(EventType::StressTestMeasured, nullptr, -1, {}, stress_.lastRate);
    if (stress_.lastRate > stress_.bestRate * (1 + config_.stressMinGain)) {
        stress_.bestRate = stress_.lastRate;
        stress_.bestRobots = robots;
        stress_.roundsWithoutGain = 0;
    } else {
        ++stress_.roundsWithoutGain;
    }

    bool finished = stress_.roundsWithoutGain >= config_.stressPatience ||
                    robots >= config_.stressMaxRobots;
    if (!finished) {
        setRobotCount(std::min(robots + config_.stressRobotStep, config_.stressMaxRobots));
        finished = static_cast<int>(agents_.size()) == robots;  // the map is full
    }
    if (finished) {
        setRobotCount(stress_.bestRobots);
        stress_.phase = StressTest::Phase::Done;
        record(EventType::StressTestDone, nullptr, -1, {}, stress_.bestRobots);
        return;
    }
    stress_.phase = StressTest::Phase::WarmingUp;
    stress_.phaseEnds = tick_ + ticksFor(config_.stressWarmupSeconds, config_.ticksPerSecond);
}

}  // namespace ff
