#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>

#include "engine/pathfinding.hpp"
#include "engine/warehouse_scenario.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

const WarehouseScenario kWarehouse;

// Every step of a path is one cell up, down, left or right, onto a walkable cell.
void expectValidPath(const Map& map, const std::vector<GridPos>& path) {
    for (std::size_t i = 0; i < path.size(); ++i) {
        EXPECT_TRUE(kWarehouse.canEnter(map, path[i])) << "step " << i;
        if (i > 0) {
            EXPECT_EQ(std::abs(path[i].x - path[i - 1].x) + std::abs(path[i].y - path[i - 1].y), 1)
                << "step " << i;
        }
    }
}

TEST(FindPath, StraightLineOnOpenFloor) {
    const Map map = test::makeMap({"#####",
                                   "#...#",
                                   "#####"});
    const auto path = findPath(map, kWarehouse, {1, 1}, {3, 1});
    ASSERT_EQ(path.size(), 3u);  // 2 steps, plus the start cell
    EXPECT_EQ(path.front(), (GridPos{1, 1}));
    EXPECT_EQ(path.back(), (GridPos{3, 1}));
}

TEST(FindPath, StartIsGoal) {
    const Map map = test::makeMap({"..."});
    EXPECT_EQ(findPath(map, kWarehouse, {1, 0}, {1, 0}), (std::vector<GridPos>{{1, 0}}));
}

TEST(FindPath, GoesAroundAShelf) {
    // From the left of the shelf to the right: up over the top, then back down.
    const Map map = test::makeMap({".....",
                                   "..S..",
                                   "..S..",
                                   "#####"});
    const auto path = findPath(map, kWarehouse, {1, 2}, {3, 2});
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path.size() - 1, 6u);  // 2 up, 2 right, 2 down
    expectValidPath(map, path);
}

TEST(FindPath, ShortestRouteOnTheSmallShop) {
    // maps/small_shop.txt: top-left corner of the floor to the far end of the packing row.
    const Map map = test::makeMap({"##########",
                                   "#..S..S..#",
                                   "#..S..S..#",
                                   "#........#",
                                   "#..S..S..#",
                                   "#..S..S..#",
                                   "#........#",
                                   "#PPPPPPPP#",
                                   "##########"});
    const auto path = findPath(map, kWarehouse, {1, 1}, {8, 7});
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path.size() - 1, 13u);  // 7 right + 6 down; the aisles allow a straight route
    expectValidPath(map, path);
}

TEST(FindPath, NoRouteWhenWalledOff) {
    const Map map = test::makeMap({"..#..",
                                   "..#..",
                                   "..#.."});
    EXPECT_TRUE(findPath(map, kWarehouse, {0, 0}, {4, 0}).empty());
}

TEST(FindPath, NoRouteToAShelfOrOffTheMap) {
    const Map map = test::makeMap({"..S.."});
    EXPECT_TRUE(findPath(map, kWarehouse, {0, 0}, {2, 0}).empty());   // shelves can't be driven onto
    EXPECT_TRUE(findPath(map, kWarehouse, {0, 0}, {9, 0}).empty());   // outside the map
    EXPECT_TRUE(findPath(map, kWarehouse, {-1, 0}, {1, 0}).empty());  // start outside the map
}

TEST(FindPath, SameInputGivesSamePath) {
    // An open room has many shortest paths; we must always pick the same one.
    const Map map = test::makeMap({"......",
                                   "......",
                                   "......",
                                   "......"});
    EXPECT_EQ(findPath(map, kWarehouse, {0, 0}, {5, 3}), findPath(map, kWarehouse, {0, 0}, {5, 3}));
}

TEST(FindPath, PicksTheClosestOfSeveralGoals) {
    const Map map = test::makeMap({".....#.",  //
                                   ".....#.",  //
                                   "......."});
    // (6, 0) looks closest in a straight line, but the wall makes it the longer way round.
    const auto path = findPath(map, kWarehouse, {4, 0}, {{6, 0}, {0, 0}});
    ASSERT_EQ(path.size(), 5u);
    EXPECT_EQ(path.back(), (GridPos{0, 0}));
}

TEST(FindPath, GoesAroundBlockedCells) {
    const Map map = test::makeMap({"...",  //
                                   "..."});
    const auto isBlocked = [](GridPos p) { return p == GridPos{1, 0}; };
    const auto path = findPath(map, kWarehouse, {0, 0}, {{2, 0}}, isBlocked);
    ASSERT_EQ(path.size(), 5u);  // down, right, right, up
    EXPECT_EQ(std::find(path.begin(), path.end(), GridPos{1, 0}), path.end());
}

TEST(RoutesFrom, GivesTheSameRoutesAsFindPathToNearest) {
    const Map map = test::smallShop();
    const auto isBlocked = [](GridPos p) { return p == GridPos{4, 3}; };
    const RoutesFrom routes(map, kWarehouse, {1, 1}, isBlocked);
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const auto isGoal = [&](GridPos p) { return p == GridPos{x, y}; };
            EXPECT_EQ(routes.toNearest({{x, y}}),
                      findPathToNearest(map, kWarehouse, {1, 1}, isGoal, isBlocked))
                << x << ", " << y;
        }
    }
}

TEST(RoutesFrom, PicksTheSamePickupSpotForEveryShelf) {
    // Most shelves have two spots, often equally far away, so this also checks the ties.
    const Map map = test::shopWithChargers();
    const RoutesFrom routes(map, kWarehouse, {4, 6});
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (map.at(x, y) == Cell::Shelf) {
                const auto isSpot = [&](GridPos p) { return kWarehouse.isPickupSpot(map, {x, y}, p); };
                EXPECT_EQ(routes.toNearest(pickupSpots(map, kWarehouse, {x, y})),
                          findPathToNearest(map, kWarehouse, {4, 6}, isSpot))
                    << x << ", " << y;
            }
        }
    }
}

TEST(PickupSpots, FindsEverySpotOnTheMap) {
    const Map map = test::shopWithChargers();
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            const std::vector<GridPos> spots = pickupSpots(map, kWarehouse, {x, y});
            for (int spotY = 0; spotY < map.height(); ++spotY) {
                for (int spotX = 0; spotX < map.width(); ++spotX) {
                    const GridPos spot{spotX, spotY};
                    EXPECT_EQ(std::count(spots.begin(), spots.end(), spot),
                              kWarehouse.isPickupSpot(map, {x, y}, spot) ? 1 : 0);
                }
            }
        }
    }
}

TEST(FindPathToNearest, PicksTheClosestGoal) {
    // Two packing cells; the one on the right is closer to the start.
    const Map map = test::makeMap({"P....S.P"});
    const auto isPacking = [&map](GridPos p) { return map.at(p.x, p.y) == Cell::DropOff; };
    // From x=4 the left P is 4 steps away and the right one is blocked by the shelf.
    EXPECT_EQ(findPathToNearest(map, kWarehouse, {4, 0}, isPacking).back(), (GridPos{0, 0}));
    // From x=6 the right P is 1 step away.
    EXPECT_EQ(findPathToNearest(map, kWarehouse, {6, 0}, isPacking).size() - 1, 1u);
}

TEST(FindPathToNearest, AvoidsBlockedCells) {
    const Map map = test::makeMap({".....",
                                   ".....",
                                   "....."});
    const auto isGoal = [](GridPos p) { return p == GridPos{4, 1}; };
    const auto robotInTheWay = [](GridPos p) { return p == GridPos{2, 1}; };
    const auto path = findPathToNearest(map, kWarehouse, {0, 1}, isGoal, robotInTheWay);
    ASSERT_EQ(path.size() - 1, 6u);  // 4 steps straight would cross (2,1), so it goes round
    for (const GridPos p : path) {
        EXPECT_NE(p, (GridPos{2, 1}));
    }
}

TEST(FindPathToNearest, EmptyWhenNoGoalReachable) {
    const Map map = test::makeMap({"..#P"});
    EXPECT_TRUE(findPathToNearest(map, kWarehouse, {0, 0}, [&map](GridPos p) {
                    return map.at(p.x, p.y) == Cell::DropOff;
                }).empty());
}

}  // namespace
}  // namespace ff
