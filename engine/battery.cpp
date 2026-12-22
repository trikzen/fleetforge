// Batteries and charging. Every step costs battery. A robot that runs low takes no more orders;
// it drives to a free charging station, stays until it is full, and goes back to work.
// One that still runs empty, e.g. in a traffic jam, crawls the rest of the way.
//
// Member functions of Simulation in a file of their own, like engine/yield_rule.cpp.
#include <algorithm>
#include <tuple>

#include "engine/simulation.hpp"

namespace ff {

// Without charging stations every robot would end up crawling, so on such a map there are no
// batteries, whatever the setting says.
bool Simulation::batteryOn() const { return config_.battery && !chargers_.empty(); }

void Simulation::setBattery(bool on) {
    config_.battery = on;
    for (Agent& agent : agents_) {
        agent.battery = config_.batterySteps;
        if (agent.state == AgentState::ToCharger || agent.state == AgentState::Charging) {
            agent.state = AgentState::Idle;  // one that stands in a station drives out by itself
            planOwnRoute(agent);
        }
    }
    record(EventType::BatterySwitched, nullptr, -1, {}, on ? 1 : 0);
}

double Simulation::batteryLevel(const Agent& agent) const {
    return static_cast<double>(agent.battery) / config_.batterySteps;
}

bool Simulation::batteryLow(const Agent& agent) const {
    return batteryOn() && agent.battery < config_.lowBatterySteps;
}

// An empty robot crawls on reserve power: it stands still, except for one tick in every
// `crawlTicks`. If it stopped for good, one empty robot in a narrow aisle would block the fleet.
bool Simulation::isRecovering(const Agent& agent) const {
    return batteryOn() && agent.battery == 0 &&
           tick_ % static_cast<std::uint64_t>(config_.crawlTicks) != 0;
}

bool Simulation::isOnCharger(const Agent& agent) const {
    return scenario_->isChargingSpot(map_, agent.current);
}

// Gives every robot that needs one a free charging station, emptiest robot first. If they are
// all taken, the robot waits for one without an order.
void Simulation::sendToChargers() {
    if (!batteryOn()) {
        return;
    }
    std::vector<Agent*> needy;
    for (Agent& agent : agents_) {
        // Its way was cut off by a broken robot: choose again.
        if (agent.state == AgentState::ToCharger &&
            stepsToCharger(agent.charger).from(agent.current) == StepsToGoal::kUnreachable) {
            agent.state = AgentState::Idle;
            planOwnRoute(agent);
        }
        if (agent.state == AgentState::Idle && batteryLow(agent)) {
            needy.push_back(&agent);
        }
    }
    std::sort(needy.begin(), needy.end(), [](const Agent* a, const Agent* b) {
        return std::tuple(a->battery, a->id) < std::tuple(b->battery, b->id);
    });

    for (Agent* agent : needy) {
        const GridPos* best = nullptr;
        int bestSteps = 0;
        for (const GridPos& charger : chargers_) {
            const bool taken = std::any_of(agents_.begin(), agents_.end(), [&](const Agent& a) {
                const bool claimed =
                    a.state == AgentState::ToCharger || a.state == AgentState::Charging;
                return (claimed && a.charger == charger) ||
                       (a.current == charger && a.id != agent->id);
            });
            if (taken) {
                continue;
            }
            const int steps = stepsToCharger(charger).from(agent->current);
            if (steps != StepsToGoal::kUnreachable && (best == nullptr || steps < bestSteps)) {
                best = &charger;
                bestSteps = steps;
            }
        }
        if (best != nullptr) {
            agent->state = AgentState::ToCharger;
            agent->charger = *best;
            planOwnRoute(*agent);
        }
    }
}

// After everybody has moved: pay for the step, charge, and see who is full or empty.
void Simulation::updateBatteries() {
    if (!batteryOn()) {
        return;
    }
    for (Agent& agent : agents_) {
        if (agent.current != agent.previous && agent.battery > 0) {
            --agent.battery;
            if (agent.battery == 0) {
                record(EventType::BatteryEmpty, &agent, agent.orderId, agent.current);
            }
        }
        if (agent.state == AgentState::ToCharger && agent.current == agent.charger) {
            agent.state = AgentState::Charging;
            agent.blocked = false;
            record(EventType::ChargingStarted, &agent, -1, agent.current, agent.battery);
        } else if (agent.state == AgentState::Charging) {
            agent.battery = std::min(config_.batterySteps, agent.battery + config_.chargePerTick);
            if (agent.battery == config_.batterySteps) {
                agent.state = AgentState::Idle;
                record(EventType::ChargingDone, &agent, -1, agent.current);
                planOwnRoute(agent);
            }
        }
    }
}

const StepsToGoal& Simulation::stepsToCharger(GridPos charger) {
    auto& steps = cellSteps_[static_cast<std::size_t>(charger.y * map_.width() + charger.x)];
    if (!steps) {
        steps.emplace(map_, *scenario_, std::vector<GridPos>{charger}, brokenRobotCells(agents_));
    }
    return *steps;
}

}  // namespace ff
