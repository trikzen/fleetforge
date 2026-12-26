#include "render/floor_paint.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "engine/map.hpp"

namespace {

using ff::Cell;
using ff::DropOffArea;
using ff::Map;
using ff::PaintBox;

constexpr float kLong = 4.4f;  // the words are about this many times as long as they are high

Map mapWith(int width, int height, int x0, int y0, int x1, int y1, Cell cell) {
    Map map(width, height);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            map.set(x, y, cell);
        }
    }
    return map;
}

TEST(FloorPaint, DropOffCellsThatTouchAreOneArea) {
    Map map = mapWith(20, 10, 1, 1, 8, 2, Cell::DropOff);
    map.set(15, 5, Cell::DropOff);
    const std::vector<DropOffArea> areas = ff::dropOffAreas(map, kLong, 0);
    ASSERT_EQ(areas.size(), 2u);
    EXPECT_EQ(areas[0].cells.size(), 16u);
    EXPECT_EQ(areas[1].cells.size(), 1u);
}

TEST(FloorPaint, WordsStayInTheirAreaAndReadAlongIt) {
    for (const bool down : {false, true}) {
        const Map map = down ? mapWith(20, 20, 3, 2, 4, 15, Cell::DropOff)
                             : mapWith(20, 20, 2, 3, 15, 4, Cell::DropOff);
        const std::vector<DropOffArea> areas = ff::dropOffAreas(map, kLong, 0);
        ASSERT_EQ(areas.size(), 1u);
        ASSERT_FALSE(areas[0].words.empty());
        for (const ff::PaintedWords& words : areas[0].words) {
            EXPECT_EQ(words.down, down);
            const float along = down ? words.y : words.x;
            const float across = down ? words.x : words.y;
            EXPECT_GE(along - words.size * kLong / 2, 2);
            EXPECT_LE(along + words.size * kLong / 2, 16);
            EXPECT_FLOAT_EQ(across, 4);
        }
    }
}

TEST(FloorPaint, WordsAreAsBigInAHugeAreaAsInANormalOneButThereAreMore) {
    const auto normal = ff::dropOffAreas(mapWith(40, 40, 1, 1, 10, 2, Cell::DropOff), kLong, 0);
    const auto huge = ff::dropOffAreas(mapWith(40, 40, 1, 1, 35, 20, Cell::DropOff), kLong, 0);
    EXPECT_FLOAT_EQ(huge[0].words[0].size, normal[0].words[0].size);
    EXPECT_GT(huge[0].words.size(), normal[0].words.size());
}

TEST(FloorPaint, NoWordsWhereNobodyCanReadThem) {
    const Map tiny = mapWith(10, 10, 4, 4, 5, 4, Cell::DropOff);
    EXPECT_TRUE(ff::dropOffAreas(tiny, kLong, 0)[0].words.empty());
    const Map fine = mapWith(20, 10, 1, 1, 12, 2, Cell::DropOff);
    EXPECT_FALSE(ff::dropOffAreas(fine, kLong, 0)[0].words.empty());
    EXPECT_TRUE(ff::dropOffAreas(fine, kLong, 2)[0].words.empty());  // the map is drawn too small
}

TEST(FloorPaint, AZoneHasABorderOnlyWhereItEnds) {
    const Map map = mapWith(10, 10, 3, 3, 5, 5, Cell::NoAccess);
    EXPECT_EQ(ff::zoneBorder(map, {4, 4}, 0.1f).size(), 0u);
    EXPECT_EQ(ff::zoneBorder(map, {4, 3}, 0.1f).size(), 1u);
    EXPECT_EQ(ff::zoneBorder(map, {3, 3}, 0.1f).size(), 2u);
}

TEST(FloorPaint, ShelfLinesOnlyLieOnTheFloor) {
    Map map = mapWith(12, 12, 4, 3, 5, 8, Cell::Shelf);
    map.set(4, 9, Cell::Wall);
    map.set(6, 5, Cell::DropOff);
    const std::vector<PaintBox> lines = ff::shelfLines(map, 0.28f, 0.07f);
    EXPECT_FALSE(lines.empty());
    for (const PaintBox& line : lines) {
        EXPECT_GT(line.width, 0);
        EXPECT_GT(line.height, 0);
        const int x = static_cast<int>(line.x + line.width / 2);
        const int y = static_cast<int>(line.y + line.height / 2);
        EXPECT_EQ(map.at(x, y), Cell::Floor) << x << ", " << y;
    }
}

}  // namespace
