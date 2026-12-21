// Random breakdowns. A robot that is driving can break down at any step. It stops where it
// is, its order goes back to its shelf for another robot, and the others go round it. After
// `repairTicks` a mechanic has fixed it and it goes back to work.
//
// A robot you break by clicking it isn't repaired by itself: that one waits for your click.
#include <algorithm>

#include "engine/simulation.hpp"

namespace ff {

void Simulation::setBreakdowns(bool on) {
    config_.breakdowns = on;
    if (!on) {
        // Fix every robot that broke down at random. The ones you broke yourself stay broken.
        for (Agent& agent : agents_) {
            if (agent.repairAt != 0) {
                repairRobot(agent.id);
            }
        }
    }
    record(EventType::BreakdownsSwitched, nullptr, -1, {}, on ? 1 : 0);
}

void Simulation::setRepairTicks(int ticks) {
    config_.repairTicks = std::max(1, ticks);
    record(EventType::RepairTimeChanged, nullptr, -1, {}, config_.repairTicks);
}

void Simulation::setStepsBetweenBreakdowns(int steps) {
    config_.stepsBetweenBreakdowns = std::max(1, steps);
    record(EventType::BreakdownRateChanged, nullptr, -1, {}, config_.stepsBetweenBreakdowns);
}

// After everybody has moved. Only random numbers while it is on, so with breakdowns off a run
// is exactly what it was before.
void Simulation::updateBreakdowns() {
    for (Agent& agent : agents_) {
        if (agent.repairAt != 0 && tick_ >= agent.repairAt) {
            repairRobot(agent.id);
        }
    }
    if (!config_.breakdowns) {
        return;
    }
    for (Agent& agent : agents_) {
        // One chance in stepsBetweenBreakdowns for every step driven.
        const bool drove = agent.current != agent.previous;
        const bool canBreak = agent.state != AgentState::Broken &&
                              agent.state != AgentState::Charging;  // just drove into a station
        if (drove && canBreak &&
            randomBelow(static_cast<std::size_t>(config_.stepsBetweenBreakdowns)) == 0) {
            agent.repairAt = tick_ + static_cast<std::uint64_t>(config_.repairTicks);
            breakRobot(agent.id);
        }
    }
}

}  // namespace ff
