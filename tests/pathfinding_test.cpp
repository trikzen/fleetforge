#include <gtest/gtest.h>

#include <cstdlib>

#include "engine/pathfinding.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Every step of a path is one cell up, down, left or right, onto a walkable cell.
void expectValidPath(const Map& map, const std::vector<GridPos>& path) {
    for (std::size_t i = 0; i < path.size(); ++i) {
        EXPECT_TRUE(map.isWalkable(path[i])) << "step " << i;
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
    const auto path = findPath(map, {1, 1}, {3, 1});
    ASSERT_EQ(path.size(), 3u);  // 2 steps, plus the start cell
    EXPECT_EQ(path.front(), (GridPos{1, 1}));
    EXPECT_EQ(path.back(), (GridPos{3, 1}));
}

TEST(FindPath, StartIsGoal) {
    const Map map = test::makeMap({"..."});
    EXPECT_EQ(findPath(map, {1, 0}, {1, 0}), (std::vector<GridPos>{{1, 0}}));
}

TEST(FindPath, GoesAroundAShelf) {
    // From the left of the shelf to the right: up over the top, then back down.
    const Map map = test::makeMap({".....",
                                   "..S..",
                                   "..S..",
                                   "#####"});
    const auto path = findPath(map, {1, 2}, {3, 2});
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
    const auto path = findPath(map, {1, 1}, {8, 7});
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path.size() - 1, 13u);  // 7 right + 6 down; the aisles allow a straight route
    expectValidPath(map, path);
}

TEST(FindPath, NoRouteWhenWalledOff) {
    const Map map = test::makeMap({"..#..",
                                   "..#..",
                                   "..#.."});
    EXPECT_TRUE(findPath(map, {0, 0}, {4, 0}).empty());
}

TEST(FindPath, NoRouteToAShelfOrOffTheMap) {
    const Map map = test::makeMap({"..S.."});
    EXPECT_TRUE(findPath(map, {0, 0}, {2, 0}).empty());   // shelves can't be driven onto
    EXPECT_TRUE(findPath(map, {0, 0}, {9, 0}).empty());   // outside the map
    EXPECT_TRUE(findPath(map, {-1, 0}, {1, 0}).empty());  // start outside the map
}

TEST(FindPath, SameInputGivesSamePath) {
    // An open room has many shortest paths; we must always pick the same one.
    const Map map = test::makeMap({"......",
                                   "......",
                                   "......",
                                   "......"});
    EXPECT_EQ(findPath(map, {0, 0}, {5, 3}), findPath(map, {0, 0}, {5, 3}));
}

}  // namespace
}  // namespace ff
