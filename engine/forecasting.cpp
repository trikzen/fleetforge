// Forecasting. The fleet guesses which shelves will get the next orders, and idle robots wait
// next to those shelves instead of wherever they happened to finish. When an order lands there,
// a robot is already close.
//
// The guess: every `forecastWindowSeconds` the orders per shelf are counted, turned into orders
// per minute, and fed to a small Kalman filter per shelf (estimation/kalman.hpp). One window's
// count is noisy (two orders or none is luck); the filter smooths the counts into an estimate of
// the shelf's real demand. Shelves above the average are "busy".
//
// The counting and the filters run always, also while forecasting is off: they never touch the
// robots or draw random numbers, and switching on mid-run then starts with a warm estimate.
// Off, no robot is ever sent to park, so a run is exactly what it was before.
//
// Member functions of Simulation, like engine/breakdowns.cpp.
#include <algorithm>
#include <cmath>

#include "engine/simulation.hpp"

namespace ff {

void Simulation::startForecast() {
    shelfIndexByCell_.assign(static_cast<std::size_t>(map_.width() * map_.height()), -1);
    shelfDemand_.clear();
    for (std::size_t i = 0; i < shelves_.size(); ++i) {
        const GridPos shelf = shelves_[i];
        shelfIndexByCell_[static_cast<std::size_t>(shelf.y * map_.width() + shelf.x)] =
            static_cast<int>(i);
        shelfDemand_.emplace_back(0.0, config_.forecastStartVariance,
                                  config_.forecastProcessNoise, config_.forecastCountNoise);
    }
    shelfOrdersThisWindow_.assign(shelves_.size(), 0);
    forecastWindowTicks_ = std::max<std::uint64_t>(
        1, static_cast<std::uint64_t>(
               std::lround(config_.forecastWindowSeconds * config_.ticksPerSecond)));
}

void Simulation::countOrderForForecast(GridPos shelf) {
    const int index = shelfIndexByCell_[static_cast<std::size_t>(shelf.y * map_.width() + shelf.x)];
    if (index >= 0) {
        ++shelfOrdersThisWindow_[static_cast<std::size_t>(index)];
    }
}

double Simulation::forecastFor(GridPos shelf) const {
    if (!map_.contains(shelf.x, shelf.y)) {
        return 0;
    }
    const int index = shelfIndexByCell_[static_cast<std::size_t>(shelf.y * map_.width() + shelf.x)];
    return index < 0 ? 0 : shelfDemand_[static_cast<std::size_t>(index)].estimate();
}

void Simulation::setForecasting(bool on) {
    config_.forecasting = on;
    if (!on) {
        for (Agent& agent : agents_) {
            if (agent.parking) {
                agent.parking = false;
                planOwnRoute(agent);  // idle again: no route, it stays where it is
            }
        }
    }
    record(EventType::ForecastingSwitched, nullptr, -1, {}, on ? 1 : 0);
}

// At the end of every window: one reading per shelf for its filter, and a new list of busy
// shelves.
void Simulation::updateForecast() {
    if (tick_ % forecastWindowTicks_ != 0) {
        return;
    }
    const double perMinute = 60.0 / config_.forecastWindowSeconds;
    for (std::size_t i = 0; i < shelves_.size(); ++i) {
        shelfDemand_[i].predict();
        shelfDemand_[i].update(shelfOrdersThisWindow_[i] * perMinute);
        shelfOrdersThisWindow_[i] = 0;
    }

    // Busy = above the average estimate. Busiest first; equal ones keep the map's order.
    double total = 0;
    for (const Kalman1D& demand : shelfDemand_) {
        total += demand.estimate();
    }
    const double average = total / static_cast<double>(shelves_.size());
    std::vector<std::size_t> busy;
    for (std::size_t i = 0; i < shelves_.size(); ++i) {
        if (shelfDemand_[i].estimate() > average) {
            busy.push_back(i);
        }
    }
    // stable_sort keeps equal elements in the order they were in, so ties are always broken
    // the same way.
    std::stable_sort(busy.begin(), busy.end(), [this](std::size_t a, std::size_t b) {
        return shelfDemand_[a].estimate() > shelfDemand_[b].estimate();
    });
    busyShelves_.clear();
    for (const std::size_t i : busy) {
        busyShelves_.push_back(shelves_[i]);
    }

    if (!config_.forecasting) {
        return;
    }
    // A robot waiting at a shelf that isn't busy any more is free to be sent somewhere else.
    for (Agent& agent : agents_) {
        if (agent.parking &&
            std::find(busyShelves_.begin(), busyShelves_.end(), agent.parkShelf) ==
                busyShelves_.end()) {
            agent.parking = false;
            planOwnRoute(agent);
        }
    }
}

// Sends idle robots to wait next to busy shelves: each busy shelf that nobody waits at yet,
// busiest first, gets the nearest idle robot. One robot per shelf, so they spread out.
void Simulation::parkIdleRobots() {
    if (!config_.forecasting) {
        return;
    }
    std::vector<Agent*> free;
    for (Agent& agent : agents_) {
        if (agent.state != AgentState::Idle) {
            agent.parking = false;  // it got a job, broke, or went to charge
        }
        if (agent.state == AgentState::Idle && !agent.parking && !batteryLow(agent) &&
            !isOnCharger(agent) && canDeliver(agent)) {
            free.push_back(&agent);
        }
    }
    for (const GridPos shelf : busyShelves_) {
        if (free.empty()) {
            return;
        }
        const bool taken = std::any_of(agents_.begin(), agents_.end(), [&](const Agent& a) {
            return a.parking && a.parkShelf == shelf;
        });
        if (taken) {
            continue;
        }
        const StepsToGoal& steps = stepsToShelf(shelf);
        auto best = free.end();
        for (auto it = free.begin(); it != free.end(); ++it) {
            const int distance = steps.from((*it)->current);
            // Strictly nearer only: on a tie the lower id, which comes first, stays.
            if (distance != StepsToGoal::kUnreachable &&
                (best == free.end() || distance < steps.from((*best)->current))) {
                best = it;
            }
        }
        if (best == free.end()) {
            continue;  // nobody can reach it (a broken robot in the way)
        }
        Agent& agent = **best;
        agent.parking = true;
        agent.parkShelf = shelf;
        record(EventType::RobotParked, &agent, -1, shelf);
        planOwnRoute(agent);
        free.erase(best);
    }
}

}  // namespace ff
