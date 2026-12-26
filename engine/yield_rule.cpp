// PathfindingKind::PlainAStar: every robot plans its own route as if it were alone, and the
// yield rule sorts out what happens when two robots meet. This is how the fleet drove up to
// v1.1; it is kept to compare with cooperative A* (engine/fleet_planner). Why each rule is
// here: DEVLOG.md #1 and #3.
//
// These are ordinary member functions of Simulation. A class can be spread over several .cpp
// files, as long as the header declares everything.
#include <algorithm>
#include <utility>

#include "engine/pathfinding.hpp"
#include "engine/simulation.hpp"

namespace ff {

namespace {

// Has the robot driven its whole route? Not the same as "has no route": see planRoute.
bool hasArrived(const Agent& agent) { return agent.nextStep >= agent.path.size(); }

}  // namespace

// Robots move one at a time, in id order, at most one cell per tick. A robot can follow
// right behind another, because the one in front moved first. If the next cell is taken,
// the yield rule decides what happens (see resolveBlock).
void Simulation::moveWithYieldRule() {
    // First, for every robot: where it was at the start of this tick, for smooth drawing.
    // Done in its own loop, because a robot can be pushed aside before its own turn comes.
    for (Agent& agent : agents_) {
        agent.previous = agent.current;
        agent.blocked = false;
    }
    std::vector<bool> moved(agents_.size(), false);  // index = robot id
    for (const Agent& agent : agents_) {
        moved[agent.id] = isHeldUp(agent);  // out of battery or a slow step: no move now
    }

    for (Agent& agent : agents_) {
        if (!isGoingSomewhere(agent) || moved[agent.id]) {
            continue;
        }
        if (agent.path.empty() && !planRoute(agent, false)) {
            continue;  // working but without a route (e.g. after stepping aside): try again next tick
        }
        if (!hasArrived(agent)) {
            const GridPos next = agent.path[agent.nextStep];
            if (Agent* other = agentAt(next)) {  // declare and test in one go: null = cell free
                agent.blocked = true;
                ++agent.blockedTicks;
                if (agent.blockedTicks == 1) {  // log when it starts waiting, not every tick
                    record(EventType::RobotBlocked, &agent, agent.orderId, agent.current);
                }
                // Last resort for knots the yield rule keeps retying: break the pattern with
                // one random step. The multiple means it tries again if there was no room.
                if (agent.blockedTicks % config_.shakeAfterBlockedTicks == 0 &&
                    other->state != AgentState::Broken && randomStep(agent, moved)) {
                    record(EventType::RobotYielded, &agent, agent.orderId, agent.current);
                    continue;
                }
                resolveBlock(agent, *other, moved);
                continue;
            }
            if (mustLetPass(agent, next)) {
                agent.blocked = true;
                ++agent.blockedTicks;
                continue;
            }
            agent.blockedTicks = 0;
            agent.current = next;
            ++agent.nextStep;
            moved[agent.id] = true;
            if (!isGoingSomewhere(agent)) {
                planOwnRoute(agent);  // out of the charging station: forget the rest of the way
                continue;
            }
        }
        if (hasArrived(agent) && agent.orderId != -1) {
            handleArrival(agent);
        }
    }
}

// The yield rule: `agent` wants the cell where `other` is standing.
void Simulation::resolveBlock(Agent& agent, Agent& other, std::vector<bool>& moved) {
    // 1. An idle robot is in the way: it steps aside. Working robots have right of way.
    if (other.state == AgentState::Idle) {
        if (moved[other.id]) {
            return;  // it only just got here; ask again next tick
        }
        if (stepAside(other, agent, moved)) {
            record(EventType::RobotYielded, &other, -1, other.current);
            return;  // agent drives on next tick, now that the cell is free
        }
        // No room for it to move: treat it like any other robot in the way (3).
    }

    // A broken robot won't move, so look for a way round it at once. No way round: wait for
    // the repair, and look again next tick.
    if (other.state == AgentState::Broken) {
        if (planRoute(agent, true) || planRoute(agent, false)) {
            agent.blockedTicks = 0;
            record(EventType::RobotReplanned, &agent, agent.orderId, agent.current);
        }
        return;
    }

    // 2. Head-on: each wants the other's cell. If both re-planned, they would do it on the
    //    same tick and could meet again forever, so exactly one of them gives way.
    const bool headOn = !hasArrived(other) && other.path[other.nextStep] == agent.current;
    if (headOn) {
        Agent& loser = hasRightOfWay(agent, other) ? other : agent;
        Agent& winner = (&loser == &agent) ? other : agent;  // & compares addresses: same robot?
        if (planRoute(loser, true)) {
            record(EventType::RobotYielded, &loser, loser.orderId, loser.current);
        } else if (!moved[loser.id] && stepAside(loser, winner, moved)) {
            // No way round from here: back off a cell, then plan from the new spot.
            if (!planRoute(loser, true)) {
                planRoute(loser, false);
            }
            record(EventType::RobotYielded, &loser, loser.orderId, loser.current);
        }
        loser.blockedTicks = 0;
        return;
    }

    // 3. Anything else (e.g. a queue behind a busy robot): wait, and after a few ticks
    //    look for a route round the robots in the way.
    if (agent.blockedTicks >= config_.replanAfterBlockedTicks && planRoute(agent, true)) {
        agent.blockedTicks = 0;  // found a way round; it starts on it next tick
        record(EventType::RobotReplanned, &agent, agent.orderId, agent.current);
    }
}

// Makes `agent` leave its cell so `winner` can have it. Usually that is one step to a free
// neighbouring cell. If it is boxed in, the robots in its way shuffle up by one cell too, like
// people in a full lift letting someone out: idle robots, and robots that `winner` has right
// of way over. Never into winner's cell. Returns false if there is no room at all.
bool Simulation::stepAside(Agent& agent, const Agent& winner, std::vector<bool>& moved) {
    const auto isFree = [&](GridPos p) { return !isOccupied(p); };
    const auto cannotShuffle = [&](GridPos p) {
        const Agent* there = agentAt(p);
        if (there == nullptr) {
            return false;  // an empty cell is no obstacle
        }
        const bool givesWay = there->state == AgentState::Idle || hasRightOfWay(winner, *there);
        return there == &winner || there->state == AgentState::Broken || moved[there->id] ||
               !givesWay;
    };
    // The chain of cells from the robot to the nearest free one. The search looks at the
    // direct neighbours first, so nobody else moves unless they have to.
    const std::vector<GridPos> chain =
        findPathToNearest(map_, *scenario_, agent.current, isFree, cannotShuffle);
    if (chain.empty()) {
        return false;
    }
    // Move the far end first, so every robot steps into a cell that was just emptied.
    for (std::size_t i = chain.size() - 1; i > 0; --i) {
        Agent& mover = *agentAt(chain[i - 1]);
        mover.current = chain[i];
        mover.path.clear();  // the old route started from the old cell; it plans a new one
        mover.nextStep = 0;
        moved[mover.id] = true;
    }
    return true;
}

// Is a robot with right of way already waiting for this free cell? Then it goes first.
// Without this, a robot that just backed out of a doorway could slip straight back in ahead of
// the robot it made room for, and the two would repeat that forever.
bool Simulation::mustLetPass(const Agent& agent, GridPos next) const {
    return std::any_of(agents_.begin(), agents_.end(), [&](const Agent& other) {
        return other.id != agent.id && other.blockedTicks > 0 && !hasArrived(other) &&
               other.path[other.nextStep] == next && hasRightOfWay(other, agent);
    });
}

// One step to a random free neighbouring cell, forgetting the old route.
bool Simulation::randomStep(Agent& agent, std::vector<bool>& moved) {
    std::vector<GridPos> choices;
    for (const GridPos d : scenario_->moves()) {
        const GridPos cell{agent.current.x + d.x, agent.current.y + d.y};
        if (scenario_->canEnter(map_, cell) && !scenario_->isChargingSpot(map_, cell) &&
            !isOccupied(cell)) {
            choices.push_back(cell);
        }
    }
    if (choices.empty()) {
        return false;
    }
    agent.current = choices[randomBelow(choices.size())];
    agent.path.clear();
    agent.nextStep = 0;
    agent.blockedTicks = 0;
    moved[agent.id] = true;
    return true;
}

// Who goes first when two robots meet head-on: one carrying an order beats one that isn't
// (it is closer to finishing), and so does one on its way to charge (it can't wait for ever).
// Otherwise the lower id goes first, so the answer never changes.
bool Simulation::hasRightOfWay(const Agent& a, const Agent& b) {
    const auto isUrgent = [](const Agent& agent) {
        return agent.isCarrying() || agent.state == AgentState::ToCharger;
    };
    if (isUrgent(a) != isUrgent(b)) {
        return isUrgent(a);
    }
    // One that is only going to wait at a busy shelf (forecasting) gives way to any other.
    if (a.parking != b.parking) {
        return b.parking;
    }
    return a.id < b.id;
}

Agent* Simulation::agentAt(GridPos cell) {
    for (Agent& agent : agents_) {
        if (agent.current == cell) {
            return &agent;
        }
    }
    return nullptr;
}

// Plans the route for the robot's current job: to a cell next to its order's shelf, to its
// charging station, or to the nearest packing station. Broken robots always count as walls; with avoidRobots, all
// other robots do.
// Returns false, and leaves the old route alone, if there is no route.
bool Simulation::planRoute(Agent& agent, bool avoidRobots) {
    const std::vector<GridPos> goals =
        agent.state == AgentState::ToPickup    ? pickupSpots(map_, *scenario_, orderById(agent.orderId).shelf)
        : agent.state == AgentState::ToCharger ? std::vector<GridPos>{agent.charger}
        : agent.parking                        ? pickupSpots(map_, *scenario_, agent.parkShelf)
                                               : dropOffs_;
    const std::vector<GridPos> broken = brokenRobotCells(agents_);
    const auto isBlocked = [&](GridPos p) {
        return avoidRobots ? isOccupied(p)
                           : std::find(broken.begin(), broken.end(), p) != broken.end();
    };

    std::vector<GridPos> path = findPath(map_, *scenario_, agent.current, goals, isBlocked);
    if (path.empty()) {
        return false;
    }
    agent.path = std::move(path);
    agent.nextStep = 1;  // path[0] is where it already is
    return true;
}

}  // namespace ff
