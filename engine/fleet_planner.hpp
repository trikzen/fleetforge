#pragma once

#include <optional>
#include <vector>

#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/scenario.hpp"

namespace ff {

// For every cell, the number of steps to the nearest goal, going round walls (kUnreachable if
// there is no way). Found with one search backwards from the goals, and then it works for a
// robot anywhere on the map.
class StepsToGoal {
public:
    static constexpr int kUnreachable = -1;

    // `obstacles` are cells that count as walls, such as broken robots.
    StepsToGoal(const Map& map, const Scenario& scenario, const std::vector<GridPos>& goals,
                const std::vector<GridPos>& obstacles);

    int from(GridPos cell) const { return steps_[cell.y * width_ + cell.x]; }

private:
    int width_;
    std::vector<int> steps_;  // one per cell, row after row
};

// What one robot wants from the plan.
struct PlanRequest {
    GridPos start;
    const StepsToGoal* goal = nullptr;  // nullptr: no job, happy anywhere, but will move aside
    bool canMove = true;                // false: broken or resting, stays where it is
    // The only charging station it may drive into, if any.
    std::optional<GridPos> charger = std::nullopt;
};

// A robot's plan: where it is after 0, 1, 2... ticks, up to the end of the window.
// plan[0] is where it is now, and the same cell twice in a row means waiting.
using TimedPath = std::vector<GridPos>;

// Decides how the whole fleet moves, so that no two robots are ever on the same cell at the
// same tick, and no two swap places (they would drive through each other).
//
// 1. Cooperative A* (David Silver, 2005). Normal A* asks "which cells?". This asks "which
//    cells, and when?". Robots plan one after another, and each one reserves its cell for
//    every tick of its plan. The next robot treats those reservations as walls that are only
//    there at that moment, so it can drive through a cell just before or just after somebody
//    else. Plans only reach `window` ticks ahead: traffic further away will have changed.
//
// 2. When it is so crowded that somebody can't get a plan, pushing (known as PIBT, priority
//    inheritance with backtracking; Okumura, 2019). Each robot claims its best next cell. If
//    somebody stands there, that one must move first, and may push the next one. It only looks
//    one tick ahead, but it always finds an answer.
class FleetPlanner {
public:
    // maxAttempts: how many times to try cooperative A* before pushing. 0 = always push.
    FleetPlanner(int window, int maxAttempts) : window_(window), maxAttempts_(maxAttempts) {}

    // `ranking` lists the indexes of `robots`, most important first.
    // The result has a plan for every robot, in the same order as `robots`.
    std::vector<TimedPath> plan(const Map& map, const Scenario& scenario,
                                const std::vector<PlanRequest>& robots,
                                const std::vector<int>& ranking);

private:
    // Cooperative A*: plans one robot, and reserves a robot's plan.
    bool planOne(const Map& map, const Scenario& scenario, const PlanRequest& robot,
                 TimedPath& path);
    void reserve(const TimedPath& path, int id);

    // Pushing.
    struct PushState {
        const Map& map;
        const Scenario& scenario;
        const std::vector<PlanRequest>& robots;
        std::vector<int> next;      // index = robot: the cell it goes to
        std::vector<int> standsOn;  // index = cell: who is there now
        std::vector<int> goesTo;    // index = cell: who will be there next tick
    };
    std::vector<TimedPath> pushThrough(const Map& map, const Scenario& scenario,
                                       const std::vector<PlanRequest>& robots,
                                       const std::vector<int>& ranking);
    bool push(PushState& state, int id, int pushedBy);

    int window_;
    int maxAttempts_;
    int width_ = 0;
    int cellCount_ = 0;
    // reserved_[tick * cellCount_ + cell] = the robot that will be there then, or kNobody.
    std::vector<int> reserved_;
    // Search notes, laid out like reserved_. Members, so the memory is reused between searches.
    std::vector<int> cost_;
    std::vector<int> usedCosts_;  // the indexes in cost_ that aren't "unknown" any more
    std::vector<int> cameFrom_;
};

}  // namespace ff
