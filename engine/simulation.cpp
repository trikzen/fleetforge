#include "engine/simulation.hpp"

#include <stdexcept>
#include <utility>

#include "engine/pathfinding.hpp"

namespace ff {

Simulation::Simulation(Map map, const Config& config) : map_(std::move(map)), rng_(config.seed) {
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            if (map_.isWalkable({x, y})) {
                walkableCells_.push_back({x, y});
            }
        }
    }
    if (walkableCells_.empty()) {
        throw std::runtime_error("the map has no floor or packing cells for a robot to stand on");
    }

    // v0.2: a single robot that drives to one random spot after another.
    Agent robot;
    robot.current = robot.previous = robot.target = randomWalkableCell();
    agents_.push_back(robot);
}

void Simulation::step() {
    ++tick_;
    for (Agent& agent : agents_) {
        agent.previous = agent.current;
        if (agent.hasArrived()) {
            chooseNewTarget(agent);  // it waits this tick and sets off on the next one
        } else {
            agent.current = agent.path[agent.nextStep];
            ++agent.nextStep;
        }
    }
}

GridPos Simulation::randomWalkableCell() {
    // Plain % rather than std::uniform_int_distribution: the standard doesn't fix how
    // that one works, so the browser build could get different numbers from the same seed.
    return walkableCells_[rng_() % walkableCells_.size()];
}

void Simulation::chooseNewTarget(Agent& agent) {
    agent.target = randomWalkableCell();
    agent.path = findPath(map_, agent.current, agent.target);
    agent.nextStep = 1;  // path[0] is where it already is
    // If there is no route, path is empty, so hasArrived() is true and it tries again next tick.
}

}  // namespace ff
