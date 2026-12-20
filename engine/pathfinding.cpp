#include "engine/pathfinding.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <limits>
#include <queue>
#include <tuple>

namespace ff {

namespace {

// Estimated steps left: the distance if nothing were in the way.
// It never overestimates, which is what makes A* find a shortest path.
int manhattan(GridPos a, GridPos b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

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

std::vector<GridPos> findPath(const Map& map, GridPos start, GridPos goal) {
    if (!map.isWalkable(start) || !map.isWalkable(goal)) {
        return {};
    }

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
    const int goalIndex = indexOf(goal);
    stepsFromStart[startIndex] = 0;
    open.push({manhattan(start, goal), manhattan(start, goal), startIndex});

    constexpr GridPos kDirections[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};  // up, right, down, left

    while (!open.empty()) {
        const int current = open.top().index;
        open.pop();
        if (done[current]) {
            continue;  // an old, worse entry for a cell we already finished
        }
        done[current] = true;

        if (current == goalIndex) {
            // Walk back from the goal to the start, then flip the list round.
            std::vector<GridPos> path;
            for (int i = goalIndex; i != -1; i = cameFrom[i]) {
                path.push_back(posOf(i));
            }
            std::reverse(path.begin(), path.end());
            return path;
        }

        const GridPos here = posOf(current);
        for (const GridPos d : kDirections) {
            const GridPos next{here.x + d.x, here.y + d.y};
            if (!map.isWalkable(next)) {
                continue;
            }
            const int nextIndex = indexOf(next);
            const int steps = stepsFromStart[current] + 1;
            if (steps < stepsFromStart[nextIndex]) {
                stepsFromStart[nextIndex] = steps;
                cameFrom[nextIndex] = current;
                const int h = manhattan(next, goal);
                open.push({steps + h, h, nextIndex});
            }
        }
    }
    return {};  // searched everything reachable without finding the goal
}

}  // namespace ff
