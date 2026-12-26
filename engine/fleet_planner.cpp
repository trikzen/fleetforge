#include "engine/fleet_planner.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>

namespace ff {

namespace {

constexpr int kNobody = -1;
constexpr int kUnknown = std::numeric_limits<int>::max();

// A place in the search: a cell at a moment. <=> compares the members in the order they are
// listed, so a priority queue takes the lowest total first, then the latest tick.
struct Candidate {
    int total;      // cost so far + estimate of what is left
    int ticksLeft;  // fewer = further along; on a tie, finish the most advanced plan first
    int index;      // tick * cellCount + cell; also makes ties come out the same every time

    auto operator<=>(const Candidate&) const = default;
};

// Like the scenario's canEnter, but charging stations are only for the robot that claimed them.
bool mayEnter(const Map& map, const Scenario& scenario, const PlanRequest& robot, GridPos cell) {
    return scenario.canEnter(map, cell) &&
           (!scenario.isChargingSpot(map, cell) || robot.charger == cell);
}

}  // namespace

StepsToGoal::StepsToGoal(const Map& map, const Scenario& scenario,
                         const std::vector<GridPos>& goals, const std::vector<GridPos>& obstacles)
    : width_(map.width()),
      steps_(static_cast<std::size_t>(map.width() * map.height()), kUnreachable) {
    const auto isObstacle = [&](GridPos p) {
        return std::find(obstacles.begin(), obstacles.end(), p) != obstacles.end();
    };
    std::queue<GridPos> frontier;
    for (const GridPos goal : goals) {
        if (scenario.canEnter(map, goal) && !isObstacle(goal)) {
            steps_[goal.y * width_ + goal.x] = 0;
            frontier.push(goal);
        }
    }
    while (!frontier.empty()) {
        const GridPos here = frontier.front();
        frontier.pop();
        if (scenario.isChargingSpot(map, here) && from(here) != 0) {
            continue;  // a robot can drive out of a charging station, but never through one
        }
        for (const GridPos d : scenario.moves()) {
            const GridPos next{here.x - d.x, here.y - d.y};  // minus: we search backwards
            if (scenario.canEnter(map, next) && from(next) == kUnreachable && !isObstacle(next)) {
                steps_[next.y * width_ + next.x] = from(here) + 1;
                frontier.push(next);
            }
        }
    }
}

std::vector<TimedPath> FleetPlanner::plan(const Map& map, const Scenario& scenario,
                                          const std::vector<PlanRequest>& robots,
                                          const std::vector<int>& ranking) {
    width_ = map.width();
    cellCount_ = map.width() * map.height();
    const auto size = static_cast<std::size_t>(cellCount_) * static_cast<std::size_t>(window_ + 1);
    if (cost_.size() != size) {  // the first plan, or another map
        cost_.assign(size, kUnknown);
        usedCosts_.clear();
    }
    cameFrom_.resize(size);

    std::vector<int> order = ranking;
    std::vector<TimedPath> paths(robots.size());
    for (int attempt = 0; attempt < maxAttempts_; ++attempt) {
        reserved_.assign(size, kNobody);
        // Robots that can't move come first: everybody has to go round them.
        for (std::size_t id = 0; id < robots.size(); ++id) {
            if (!robots[id].canMove) {
                paths[id].assign(static_cast<std::size_t>(window_) + 1, robots[id].start);
                reserve(paths[id], static_cast<int>(id));
            }
        }

        const auto stuck = std::find_if(order.begin(), order.end(), [&](int id) {
            const auto i = static_cast<std::size_t>(id);
            if (!robots[i].canMove) {
                return false;
            }
            if (!planOne(map, scenario, robots[i], paths[i])) {
                return true;
            }
            reserve(paths[i], id);
            return false;
        });
        if (stuck == order.end()) {
            return paths;  // everybody has a plan
        }
        // The robots before this one left it no way out, not even waiting. Start again with
        // this one earlier: right after the robot that wants its cell, so it gets first pick
        // of the ways out. If it already was right after that one, then before it.
        const auto i = static_cast<std::size_t>(*stuck);
        const int cell = robots[i].start.y * width_ + robots[i].start.x;
        int wantedBy = kNobody;
        for (int tick = 1; tick <= window_ && wantedBy == kNobody; ++tick) {
            wantedBy = reserved_[static_cast<std::size_t>(tick * cellCount_ + cell)];
        }
        auto target = std::find(order.begin(), stuck, wantedBy);
        if (target == stuck) {
            target = order.begin();  // boxed in by several robots, none of them on its cell
        } else if (target + 1 != stuck) {
            ++target;
        }
        // rotate moves it from its place to target, and shifts the ones between back by one.
        std::rotate(target, stuck, stuck + 1);
    }
    return pushThrough(map, scenario, robots, ranking);
}

std::vector<TimedPath> FleetPlanner::pushThrough(const Map& map, const Scenario& scenario,
                                                 const std::vector<PlanRequest>& robots,
                                                 const std::vector<int>& ranking) {
    PushState state{map, scenario, robots, {}, {}, {}};
    state.next.assign(robots.size(), kNobody);
    state.standsOn.assign(static_cast<std::size_t>(cellCount_), kNobody);
    state.goesTo.assign(static_cast<std::size_t>(cellCount_), kNobody);
    for (std::size_t id = 0; id < robots.size(); ++id) {
        const int cell = robots[id].start.y * width_ + robots[id].start.x;
        state.standsOn[static_cast<std::size_t>(cell)] = static_cast<int>(id);
        if (!robots[id].canMove) {
            state.next[id] = cell;
            state.goesTo[static_cast<std::size_t>(cell)] = static_cast<int>(id);
        }
    }
    for (const int id : ranking) {
        if (state.next[static_cast<std::size_t>(id)] == kNobody) {
            push(state, id, kNobody);
        }
    }

    std::vector<TimedPath> paths;
    for (std::size_t id = 0; id < robots.size(); ++id) {
        const GridPos next{state.next[id] % width_, state.next[id] / width_};
        paths.emplace_back(static_cast<std::size_t>(window_) + 1, next);
        paths.back().front() = robots[id].start;
    }
    return paths;
}

// Finds a next cell for one robot. Returns false if it can't leave its cell.
bool FleetPlanner::push(PushState& state, int id, int pushedBy) {
    const auto robot = static_cast<std::size_t>(id);
    const PlanRequest& request = state.robots[robot];
    const GridPos here = request.start;
    const int hereCell = here.y * width_ + here.x;

    // Where it could go, best first: closest to its goal, then cells nobody stands on.
    struct Option {
        int stepsLeft;
        bool taken;
        int cell;
        auto operator<=>(const Option&) const = default;
    };
    std::vector<Option> options;
    const auto addOption = [&](GridPos p, int extra) {
        const int cell = p.y * width_ + p.x;
        const int steps = request.goal ? request.goal->from(p) : extra;
        const int standing = state.standsOn[static_cast<std::size_t>(cell)];
        options.push_back({steps == StepsToGoal::kUnreachable ? cellCount_ : steps,
                           standing != kNobody && standing != id, cell});
    };
    addOption(here, 0);
    for (const GridPos d : state.scenario.moves()) {
        const GridPos p{here.x + d.x, here.y + d.y};
        if (mayEnter(state.map, state.scenario, request, p)) {
            addOption(p, 1);  // a robot without a job would rather stay
        }
    }
    std::sort(options.begin(), options.end());

    for (const Option& option : options) {
        const auto cell = static_cast<std::size_t>(option.cell);
        const bool swap = pushedBy != kNobody && state.standsOn[cell] == pushedBy;
        if (state.goesTo[cell] != kNobody || swap) {
            continue;
        }
        state.goesTo[cell] = id;
        state.next[robot] = option.cell;
        const int other = state.standsOn[cell];
        if (other == kNobody || other == id || state.next[static_cast<std::size_t>(other)] != kNobody ||
            push(state, other, id)) {
            return true;
        }
        // The robot there can't get out of the way. It has claimed its own cell by now, so
        // there is nothing to undo; try the next best.
    }
    state.goesTo[static_cast<std::size_t>(hereCell)] = id;
    state.next[robot] = hereCell;
    return false;
}

void FleetPlanner::reserve(const TimedPath& path, int id) {
    for (std::size_t tick = 0; tick < path.size(); ++tick) {
        const int cell = path[tick].y * width_ + path[tick].x;
        reserved_[tick * static_cast<std::size_t>(cellCount_) + static_cast<std::size_t>(cell)] = id;
    }
}

// A* over (cell, tick). A robot with a job pays 1 for every tick it isn't at its goal. One
// without a job pays 1 for every move, so it only moves if somebody needs its cell.
bool FleetPlanner::planOne(const Map& map, const Scenario& scenario, const PlanRequest& robot,
                           TimedPath& path) {
    // Only the entries the last search filled in. That is a small part of the table, and clearing all
    // of it for every robot took longer than the search itself.
    for (const int index : usedCosts_) {
        cost_[index] = kUnknown;
    }
    usedCosts_.clear();
    const auto stepsLeft = [&](GridPos p) {
        const int steps = robot.goal ? robot.goal->from(p) : 0;
        return steps == StepsToGoal::kUnreachable ? cellCount_ : steps;  // no way: far away
    };
    const auto cellOf = [&](GridPos p) { return p.y * width_ + p.x; };

    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> open;
    const int start = cellOf(robot.start);
    cost_[start] = 0;
    usedCosts_.push_back(start);
    cameFrom_[start] = -1;
    open.push({stepsLeft(robot.start), window_, start});

    while (!open.empty()) {
        const Candidate best = open.top();
        open.pop();
        const int tick = best.index / cellCount_;
        const int cell = best.index % cellCount_;
        const GridPos here{cell % width_, cell / width_};
        if (best.total > cost_[best.index] + stepsLeft(here)) {
            continue;  // an old, worse entry
        }
        if (tick == window_) {
            path.assign(static_cast<std::size_t>(window_) + 1, here);
            for (int i = best.index; i != -1; i = cameFrom_[i]) {
                const int c = i % cellCount_;
                path[static_cast<std::size_t>(i / cellCount_)] = {c % width_, c / width_};
            }
            return true;
        }

        const int nextLayer = (tick + 1) * cellCount_;
        const auto tryGo = [&](GridPos next, bool isMove) {
            const int nextCell = cellOf(next);
            if (reserved_[nextLayer + nextCell] != kNobody) {
                return;  // somebody will be there then
            }
            // Swapping places: the robot that is on `next` now will be here next tick.
            const int there = reserved_[tick * cellCount_ + nextCell];
            if (isMove && there != kNobody && reserved_[nextLayer + cell] == there) {
                return;
            }
            const bool pays = robot.goal ? stepsLeft(here) > 0 || isMove : isMove;
            const int cost = cost_[best.index] + (pays ? 1 : 0);
            const int index = nextLayer + nextCell;
            if (cost < cost_[index]) {
                if (cost_[index] == kUnknown) {
                    usedCosts_.push_back(index);
                }
                cost_[index] = cost;
                cameFrom_[index] = best.index;
                open.push({cost + stepsLeft(next), window_ - tick - 1, index});
            }
        };
        for (const GridPos d : scenario.moves()) {
            const GridPos next{here.x + d.x, here.y + d.y};
            if (mayEnter(map, scenario, robot, next)) {
                tryGo(next, true);
            }
        }
        tryGo(here, false);  // wait
    }
    return false;
}

}  // namespace ff
