// Breakdowns. A robot stops where it is, its order goes back to its shelf for another robot, and
// the others go round it. After `repairTicks` a mechanic has fixed it and it goes back to work.
//
// Two things break a robot, and after that there is no difference: you do it (a click on the robot
// or the button), or, with random breakdowns on, it happens at any step it drives.
#include <algorithm>

#include "engine/simulation.hpp"

namespace ff {

void Simulation::breakRobot(int id) {
    breakDown(agents_.at(static_cast<std::size_t>(id)), false);  // .at() throws on a bad id
}

void Simulation::breakDown(Agent& agent, bool random) {
    if (agent.state == AgentState::Broken) {
        return;
    }
    releaseOrder(agent);
    agent.state = AgentState::Broken;
    agent.blocked = false;
    agent.blockedTicks = 0;
    agent.repairAt = tick_ + static_cast<std::uint64_t>(config_.repairTicks);
    record(EventType::RobotBroken, &agent, -1, agent.current, random ? 1 : 0);
    forgetDistances();
}

void Simulation::repairRobot(int id) {
    Agent& agent = agents_.at(static_cast<std::size_t>(id));
    if (agent.state == AgentState::Broken) {
        agent.state = AgentState::Idle;
        agent.battery = config_.batterySteps;
        record(EventType::RobotRepaired, &agent, -1, agent.current);
        forgetDistances();
    }
}

void Simulation::setBreakdowns(bool on) {
    config_.breakdowns = on;
    if (!on) {
        for (const Agent& agent : agents_) {
            repairRobot(agent.id);  // does nothing if it isn't broken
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

// After everybody has moved. Repairs are always done; random numbers are only drawn while random
// breakdowns are on, so with them off a run is exactly what it was before.
void Simulation::updateBreakdowns() {
    for (Agent& agent : agents_) {
        if (agent.state == AgentState::Broken && tick_ >= agent.repairAt) {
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
            breakDown(agent, true);
        }
    }
}

}  // namespace ff
