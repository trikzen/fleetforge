#include "engine/pathfinding.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <tuple>

namespace ff {

namespace {

// Can a route go through this cell? Not through a charging station: that is only a place to end
// up, and a robot may be standing there for a long time.
bool canPass(const Map& map, const Scenario& scenario, GridPos cell) {
    return scenario.canEnter(map, cell) && !scenario.isChargingSpot(map, cell);
}

}  // namespace

namespace {

// One entry in the "cells to look at next" queue.
struct Candidate {
    int f;      // steps so far + estimated steps left
    int h;      // estimated steps left, used to break ties
    int index;  // which cell, as an index into the flat arrays below

    // Compares f, then h, then index. Used by std::greater to put the smallest first.
    bool operator>(const Candidate& other) const {
        return std::tie(f, h, index) > std::tie(other.f, other.h, other.index);
    }
};

}  // namespace

std::vector<GridPos> findPath(const Map& map, const Scenario& scenario, GridPos start,
                              GridPos goal) {
    return findPath(map, scenario, start, std::vector<GridPos>{goal});
}

std::vector<GridPos> findPath(const Map& map, const Scenario& scenario, GridPos start,
                              const std::vector<GridPos>& goals,
                              const std::function<bool(GridPos)>& isBlocked) {
    if (!scenario.canEnter(map, start) || goals.empty()) {
        return {};
    }
    // The estimate to the closest goal. Still never more than the real number of steps, so A*
    // still finds the shortest path.
    const auto estimate = [&](GridPos p) {
        int best = std::numeric_limits<int>::max();
        for (const GridPos goal : goals) {
            best = std::min(best, scenario.estimateSteps(p, goal));
        }
        return best;
    };

    const int width = map.width();
    const int cellCount = width * map.height();
    const auto indexOf = [width](GridPos p) { return p.y * width + p.x; };
    const auto posOf = [width](int i) { return GridPos{i % width, i / width}; };

    constexpr int kUnknown = std::numeric_limits<int>::max();
    std::vector<int> stepsFromStart(cellCount, kUnknown);  // best number of steps found so far
    std::vector<int> cameFrom(cellCount, -1);              // previous cell on that best route
    std::vector<bool> done(cellCount, false);              // shortest route already known

    // A min-heap: top() is always the candidate with the smallest f.
    std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> open;

    const int startIndex = indexOf(start);
    stepsFromStart[startIndex] = 0;
    const int startEstimate = estimate(start);
    open.push({startEstimate, startEstimate, startIndex});

    while (!open.empty()) {
        const int current = open.top().index;
        open.pop();
        if (done[current]) {
            continue;  // an old, worse entry for a cell we already finished
        }
        done[current] = true;

        const GridPos here = posOf(current);
        if (std::find(goals.begin(), goals.end(), here) != goals.end()) {
            // Walk back from the goal to the start, then flip the list round.
            std::vector<GridPos> path;
            for (int i = current; i != -1; i = cameFrom[i]) {
                path.push_back(posOf(i));
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        for (const GridPos d : scenario.moves()) {
            const GridPos next{here.x + d.x, here.y + d.y};
            const bool isGoal = std::find(goals.begin(), goals.end(), next) != goals.end();
            if (!(isGoal ? scenario.canEnter(map, next) : canPass(map, scenario, next)) ||
                (isBlocked && isBlocked(next))) {
                continue;
            }
            const int nextIndex = indexOf(next);
            const int steps = stepsFromStart[current] + 1;
            if (steps < stepsFromStart[nextIndex]) {
                stepsFromStart[nextIndex] = steps;
                cameFrom[nextIndex] = current;
                const int h = estimate(next);
                open.push({steps + h, h, nextIndex});
            }
        }
    }
    return {};  // searched everything reachable without finding the goal
}

std::vector<GridPos> findPathToNearest(const Map& map, const Scenario& scenario, GridPos start,
                                       const std::function<bool(GridPos)>& isGoal,
                                       const std::function<bool(GridPos)>& isBlocked) {
    if (!scenario.canEnter(map, start)) {
        return {};
    }

    const int width = map.width();
    const auto indexOf = [width](GridPos p) { return p.y * width + p.x; };
    const auto posOf = [width](int i) { return GridPos{i % width, i / width}; };

    // Every step costs the same, so plain breadth-first search finds the nearest goal:
    // it looks at all cells 1 step away, then all cells 2 steps away, and so on.
    std::vector<int> cameFrom(width * map.height(), -1);
    std::vector<bool> seen(width * map.height(), false);
    std::queue<int> frontier;
    frontier.push(indexOf(start));
    seen[indexOf(start)] = true;

    while (!frontier.empty()) {
        const int current = frontier.front();
        frontier.pop();
        const GridPos here = posOf(current);

        if (isGoal(here)) {
            std::vector<GridPos> path;
            for (int i = current; i != -1; i = cameFrom[i]) {
                path.push_back(posOf(i));
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        for (const GridPos d : scenario.moves()) {
            const GridPos next{here.x + d.x, here.y + d.y};
            if (canPass(map, scenario, next) && !seen[indexOf(next)] && !(isBlocked && isBlocked(next))) {
                seen[indexOf(next)] = true;
                cameFrom[indexOf(next)] = current;
                frontier.push(indexOf(next));
            }
        }
    }
    return {};
}

std::vector<GridPos> pickupSpots(const Map& map, const Scenario& scenario, GridPos shelf) {
    std::vector<GridPos> spots;
    const auto addIfSpot = [&](GridPos cell) {
        if (scenario.isPickupSpot(map, shelf, cell)) {
            spots.push_back(cell);
        }
    };
    addIfSpot(shelf);
    for (const GridPos d : scenario.moves()) {
        addIfSpot({shelf.x + d.x, shelf.y + d.y});
    }
    return spots;
}

RoutesFrom::RoutesFrom(const Map& map, const Scenario& scenario, GridPos start,
                       const std::function<bool(GridPos)>& isBlocked)
    : width_(map.width()),
      reachedAs_(static_cast<std::size_t>(map.width() * map.height()), -1),
      cameFrom_(reachedAs_.size(), -1) {
    if (!scenario.canEnter(map, start)) {
        return;
    }
    const int startIndex = start.y * width_ + start.x;
    // Every reached cell, closest first. It is also the queue: i is the next one to look around from.
    std::vector<int> reached = {startIndex};
    reachedAs_[startIndex] = 0;

    for (std::size_t i = 0; i < reached.size(); ++i) {
        const int current = reached[i];
        for (const GridPos d : scenario.moves()) {
            const GridPos next{current % width_ + d.x, current / width_ + d.y};
            if (!canPass(map, scenario, next) || (isBlocked && isBlocked(next))) {
                continue;
            }
            const int nextIndex = next.y * width_ + next.x;
            if (reachedAs_[nextIndex] == -1) {
                reachedAs_[nextIndex] = static_cast<int>(reached.size());
                cameFrom_[nextIndex] = current;
                reached.push_back(nextIndex);
            }
        }
    }
}

// The goal that was reached first is the nearest one. Going by that number, and not by the distance,
// also picks the same one as findPathToNearest when two are equally far.
std::vector<GridPos> RoutesFrom::toNearest(const std::vector<GridPos>& goals) const {
    int nearest = -1;
    for (const GridPos goal : goals) {
        const int cell = goal.y * width_ + goal.x;
        const bool reached = reachedAs_[cell] != -1;
        if (reached && (nearest == -1 || reachedAs_[cell] < reachedAs_[nearest])) {
            nearest = cell;
        }
    }
    std::vector<GridPos> path;
    for (int i = nearest; i != -1; i = cameFrom_[i]) {
        path.push_back({i % width_, i / width_});
    }
    std::reverse(path.begin(), path.end());
    return path;
}

}  // namespace ff
