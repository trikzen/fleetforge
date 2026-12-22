// Variable travel times. In a real warehouse a step doesn't always take the same time: a robot
// waits for a person to cross, a wheel slips, the floor is wet. Here each step a robot drives
// has a small chance (`slowStepPercent`) of being a slow one, which holds the robot where it
// arrived for `slowStepTicks` extra ticks. So the time a trip takes is no longer certain.
//
// Off by default; then no robot is ever held up and no random numbers are drawn, so a run is
// exactly what it was before. Member functions of Simulation, like engine/breakdowns.cpp.
#include <algorithm>

#include "engine/simulation.hpp"

namespace ff {

void Simulation::setVariableTravel(bool on) {
    config_.variableTravel = on;
    if (!on) {
        for (Agent& agent : agents_) {
            agent.slowUntil = 0;  // whoever is held up goes on at once
        }
    }
    record(EventType::TravelTimesSwitched, nullptr, -1, {}, on ? 1 : 0);
}

void Simulation::setSlowStepPercent(int percent) {
    config_.slowStepPercent = std::clamp(percent, 0, 100);
    record(EventType::SlowStepChanged, nullptr, -1, {}, config_.slowStepPercent);
}

// Held up by a slow step: it can't move this tick. slowUntil stays 0 while this is off, and
// the tick is never below 0, so off this is always false.
bool Simulation::isSlowed(const Agent& agent) const { return tick_ < agent.slowUntil; }

// A robot that can't drive this tick, for either reason: a slow step, or an empty battery.
bool Simulation::isHeldUp(const Agent& agent) const {
    return isRecovering(agent) || isSlowed(agent);
}

// After everybody has moved: one roll of the dice for every robot that just drove a step.
void Simulation::updateTravelTimes() {
    if (!config_.variableTravel) {
        return;
    }
    for (Agent& agent : agents_) {
        const bool drove = agent.current != agent.previous;
        if (drove && agent.state != AgentState::Broken &&
            static_cast<int>(randomBelow(100)) < config_.slowStepPercent) {
            agent.slowUntil = tick_ + 1 + static_cast<std::uint64_t>(config_.slowStepTicks);
            record(EventType::RobotSlowed, &agent, agent.orderId, agent.current,
                   static_cast<double>(agent.slowUntil));
        }
    }
}

}  // namespace ff
