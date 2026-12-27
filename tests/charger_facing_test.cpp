#include "render/charger_facing.hpp"

#include <gtest/gtest.h>

#include <vector>

#include "engine/map.hpp"

namespace {

using ff::Cell;
using ff::GridPos;
using ff::Map;

// A room with walls all round and chargers in these cells.
Map roomWith(const std::vector<GridPos>& chargers) {
    Map map(12, 10);
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            if (x == 0 || y == 0 || x == map.width() - 1 || y == map.height() - 1) {
                map.set(x, y, Cell::Wall);
            }
        }
    }
    for (const GridPos& cell : chargers) {
        map.set(cell.x, cell.y, Cell::Charger);
    }
    return map;
}

void expectAllFace(const std::vector<GridPos>& chargers, GridPos wanted) {
    const Map map = roomWith(chargers);
    for (const GridPos& cell : chargers) {
        const auto facing = ff::chargerFacing(map, cell);
        ASSERT_TRUE(facing.has_value()) << "charger at " << cell.x << ", " << cell.y;
        EXPECT_EQ(facing->x, wanted.x) << "charger at " << cell.x << ", " << cell.y;
        EXPECT_EQ(facing->y, wanted.y) << "charger at " << cell.x << ", " << cell.y;
    }
}

TEST(ChargerFacing, RowInAnOuterWallFacesInside) {
    expectAllFace({{4, 0}, {5, 0}, {6, 0}}, {0, 1});
    expectAllFace({{4, 9}, {5, 9}, {6, 9}}, {0, -1});
    expectAllFace({{0, 4}, {0, 5}, {0, 6}}, {1, 0});
    expectAllFace({{11, 4}, {11, 5}, {11, 6}}, {-1, 0});
}

TEST(ChargerFacing, RowAlongAWallStaysInLineInTheCorner) {
    expectAllFace({{1, 1}, {2, 1}, {3, 1}}, {0, 1});
    expectAllFace({{8, 1}, {9, 1}, {10, 1}}, {0, 1});
    expectAllFace({{1, 8}, {2, 8}, {3, 8}}, {0, -1});
    expectAllFace({{1, 1}, {1, 2}, {1, 3}}, {1, 0});
    expectAllFace({{1, 6}, {1, 7}, {1, 8}}, {1, 0});
    expectAllFace({{10, 1}, {10, 2}, {10, 3}}, {-1, 0});
    expectAllFace({{10, 6}, {10, 7}, {10, 8}}, {-1, 0});
}

TEST(ChargerFacing, LoneChargerInACornerStillHasATower) {
    EXPECT_TRUE(ff::chargerFacing(roomWith({{1, 1}}), {1, 1}).has_value());
}

TEST(ChargerFacing, NoWallBehindItMeansNoTower) {
    EXPECT_FALSE(ff::chargerFacing(roomWith({{5, 5}}), {5, 5}).has_value());
}

}  // namespace
