#include <gtest/gtest.h>

#include <algorithm>

#include "engine/fleet_planner.hpp"
#include "engine/warehouse_scenario.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

const WarehouseScenario kWarehouse;
constexpr int kWindow = 8;

void expectNoClashes(const std::vector<TimedPath>& plans) {
    for (std::size_t a = 0; a < plans.size(); ++a) {
        ASSERT_EQ(plans[a].size(), static_cast<std::size_t>(kWindow) + 1);
        for (std::size_t b = a + 1; b < plans.size(); ++b) {
            for (std::size_t t = 0; t <= kWindow; ++t) {
                EXPECT_NE(plans[a][t], plans[b][t]) << a << " and " << b << " at tick " << t;
                if (t > 0) {
                    EXPECT_FALSE(plans[a][t] == plans[b][t - 1] && plans[b][t] == plans[a][t - 1])
                        << a << " and " << b << " swap places at tick " << t;
                }
            }
        }
    }
}

TEST(FleetPlanner, HeadOnTheLessImportantRobotUsesThePassingBay) {
    const Map map = test::makeMap({"####.##",  //
                                   ".......",  //
                                   "#######"});
    const StepsToGoal toRight(map, kWarehouse, {{6, 1}}, {});
    const StepsToGoal toLeft(map, kWarehouse, {{0, 1}}, {});
    const std::vector<PlanRequest> robots = {{{0, 1}, &toRight}, {{6, 1}, &toLeft}};
    FleetPlanner planner(kWindow, 3);
    const auto plans = planner.plan(map, kWarehouse, robots, {0, 1});
    expectNoClashes(plans);
    EXPECT_EQ(plans[0][6], (GridPos{6, 1}));  // robot 0 drives straight on, 6 steps
    EXPECT_NE(std::find(plans[1].begin(), plans[1].end(), GridPos{4, 0}), plans[1].end());
}

TEST(FleetPlanner, DrivesThroughACellRightAfterAnotherRobotLeftIt) {
    const Map map = test::makeMap({"....."});
    const StepsToGoal toRight(map, kWarehouse, {{4, 0}}, {});
    // Robot 1 follows right behind robot 0 without waiting, because it knows when each cell is
    // free again.
    const std::vector<PlanRequest> robots = {{{1, 0}, &toRight}, {{0, 0}, &toRight}};
    const auto plans = FleetPlanner(kWindow, 3).plan(map, kWarehouse, robots, {0, 1});
    expectNoClashes(plans);
    EXPECT_EQ(plans[0][3], (GridPos{4, 0}));
    EXPECT_EQ(plans[1][3], (GridPos{3, 0}));
}

TEST(FleetPlanner, IdleRobotStaysUnlessItsCellIsNeeded) {
    const Map map = test::makeMap({".....",  //
                                   "....."});
    const StepsToGoal toRight(map, kWarehouse, {{4, 0}}, {});
    const std::vector<PlanRequest> robots = {
        {{0, 0}, &toRight}, {{2, 0}}, {{4, 1}}};  // 1 is in the way, 2 is not
    const auto plans = FleetPlanner(kWindow, 3).plan(map, kWarehouse, robots, {0, 1, 2});
    expectNoClashes(plans);
    EXPECT_EQ(plans[0][4], (GridPos{4, 0}));  // no detour and no waiting
    EXPECT_EQ(plans[2].front(), plans[2].back());
}

TEST(FleetPlanner, BrokenRobotNeverMoves) {
    const Map map = test::makeMap({"...",  //
                                   "..."});
    const StepsToGoal toRight(map, kWarehouse, {{2, 0}}, {{1, 0}});
    const std::vector<PlanRequest> robots = {{{0, 0}, &toRight}, {{1, 0}, nullptr, false}};
    for (const int attempts : {3, 0}) {  // cooperative A*, and pushing only
        const auto plans = FleetPlanner(kWindow, attempts).plan(map, kWarehouse, robots, {0, 1});
        expectNoClashes(plans);
        for (const GridPos cell : plans[1]) {
            EXPECT_EQ(cell, (GridPos{1, 0}));
        }
    }
}

// Five robots and one gap: only shuffling up gets anybody anywhere.
// The planner keeps its search table between plans. What an earlier plan left in it must not count.
TEST(FleetPlanner, EarlierPlansLeaveNothingBehind) {
    const Map wide = test::smallShop();
    const Map narrow = test::makeMap({"####.##",  //
                                      ".......",  //
                                      "#######"});
    const Map tall = test::makeMap({"#.#", "#.#", "#..", "#.#", "#.#", "#.#", "#.#"});  // as many cells as narrow
    const StepsToGoal wideGoal(wide, kWarehouse, {{8, 7}}, {});
    const StepsToGoal narrowGoal(narrow, kWarehouse, {{6, 1}}, {});
    const StepsToGoal narrowBack(narrow, kWarehouse, {{0, 1}}, {});
    const StepsToGoal tallGoal(tall, kWarehouse, {{1, 6}}, {});
    const std::vector<PlanRequest> inWide = {{{1, 1}, &wideGoal}, {{2, 1}, &wideGoal}, {{4, 3}}};
    const std::vector<PlanRequest> inNarrow = {{{0, 1}, &narrowGoal}, {{6, 1}, &narrowBack}};
    const std::vector<PlanRequest> inTall = {{{1, 0}, &tallGoal}, {{1, 3}}};

    FleetPlanner used(kWindow, 3);
    for (int round = 0; round < 3; ++round) {
        EXPECT_EQ(used.plan(wide, kWarehouse, inWide, {0, 1, 2}),
                  FleetPlanner(kWindow, 3).plan(wide, kWarehouse, inWide, {0, 1, 2}));
        EXPECT_EQ(used.plan(narrow, kWarehouse, inNarrow, {0, 1}),
                  FleetPlanner(kWindow, 3).plan(narrow, kWarehouse, inNarrow, {0, 1}));
        EXPECT_EQ(used.plan(tall, kWarehouse, inTall, {0, 1}),
                  FleetPlanner(kWindow, 3).plan(tall, kWarehouse, inTall, {0, 1}));
    }
}

TEST(FleetPlanner, PushingWorksWithOneFreeCell) {
    const Map map = test::makeMap({"...",  //
                                   "..."});
    const StepsToGoal toGoal(map, kWarehouse, {{2, 1}}, {});
    std::vector<PlanRequest> robots = {{{0, 0}, &toGoal}, {{1, 0}}, {{2, 0}}, {{1, 1}}, {{2, 1}}};
    FleetPlanner pushOnly(kWindow, 0);
    int ticks = 0;
    while (robots[0].start != GridPos{2, 1} && ticks < 50) {
        const auto plans = pushOnly.plan(map, kWarehouse, robots, {0, 1, 2, 3, 4});
        expectNoClashes(plans);
        for (std::size_t i = 0; i < robots.size(); ++i) {
            robots[i].start = plans[i][1];
        }
        ++ticks;
    }
    EXPECT_LT(ticks, 50);
}

}  // namespace
}  // namespace ff
