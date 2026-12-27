#include "apps/app/map_buttons.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

using ff::Box;
using ff::MapButtons;

constexpr float kMenuContent = 240;  // about as high as what is in the menu

// Under a top bar of 60, as in the app. From the narrowest map that a low, zoomed-in window can
// leave next to the cards, to a very wide one.
std::vector<Box> maps() {
    std::vector<Box> all;
    for (float width = 230; width <= 1600; width += 7) {
        all.push_back({0, 60, width, 800});
    }
    return all;
}

bool overlap(const Box& a, const Box& b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

bool inside(const Box& box, const Box& map) {
    return box.x >= map.x && box.y >= map.y && box.x + box.width <= map.x + map.width &&
           box.y + box.height <= map.y + map.height;
}

// Where the frame counter is: what placeMapButtons() keeps free for it.
Box fpsBox(const Box& map) {
    return {map.x + ff::kMapMargin, map.y + ff::kMapMargin, ff::kForFps - ff::kMapGap,
            ff::kGroupHeight};
}

TEST(MapButtons, NeverOverlapEachOtherOrTheFrameCounter) {
    for (const Box& map : maps()) {
        const MapButtons b = ff::placeMapButtons(map);
        EXPECT_FALSE(overlap(b.menuButton, b.view)) << map.width;
        EXPECT_FALSE(overlap(b.menuButton, b.cameras)) << map.width;
        EXPECT_FALSE(overlap(b.view, b.cameras)) << map.width;
        for (const Box& group : {b.menuButton, b.view, b.cameras}) {
            EXPECT_FALSE(overlap(group, fpsBox(map))) << map.width;
            EXPECT_TRUE(inside(group, map)) << map.width;
        }
    }
}

TEST(MapButtons, OnAWideMapTheyAreInOneRowWithViewAtTheRight) {
    const MapButtons b = ff::placeMapButtons({0, 60, 900, 800});
    EXPECT_FLOAT_EQ(b.menuButton.x + b.menuButton.width, 900 - ff::kMapMargin);
    EXPECT_FLOAT_EQ(b.view.x + b.view.width, b.menuButton.x - ff::kMapGap);
    EXPECT_FLOAT_EQ(b.cameras.x + b.cameras.width, b.view.x - ff::kMapGap);
    EXPECT_FLOAT_EQ(b.view.y, b.menuButton.y);
    EXPECT_FLOAT_EQ(b.cameras.y, b.menuButton.y);
}

TEST(MapButtons, WithoutRoomTheCamerasGoToASecondRow) {
    const MapButtons b = ff::placeMapButtons({0, 60, 400, 800});
    EXPECT_FLOAT_EQ(b.view.y, b.menuButton.y);
    EXPECT_FLOAT_EQ(b.cameras.y, b.menuButton.y + ff::kGroupHeight + ff::kMapGap);
    EXPECT_FLOAT_EQ(b.cameras.width, ff::kCamerasWidth);
}

TEST(MapButtons, TheMenuIsInsideTheMapAndUnderAllButtons) {
    for (const Box& map : maps()) {
        const MapButtons b = ff::placeMapButtons(map);
        for (const bool in3D : {false, true}) {
            const Box menu = ff::placeMenu(map, in3D, kMenuContent);
            EXPECT_TRUE(inside(menu, map)) << map.width;
            EXPECT_FLOAT_EQ(menu.height, kMenuContent) << map.width;
            EXPECT_FALSE(overlap(menu, b.menuButton)) << map.width;
            EXPECT_FALSE(overlap(menu, b.view)) << map.width;
            EXPECT_FALSE(in3D && overlap(menu, b.cameras)) << map.width;
            EXPECT_FALSE(overlap(menu, fpsBox(map))) << map.width;
        }
    }
}

TEST(MapButtons, TheMenuIsAsWideAsItWantsWhereThatFits) {
    EXPECT_FLOAT_EQ(ff::placeMenu({0, 60, 900, 800}, false, kMenuContent).width, ff::kMenuWidth);
    EXPECT_FLOAT_EQ(ff::placeMenu({0, 60, 300, 800}, false, kMenuContent).width,
                    300 - 2 * ff::kMapMargin);
}

// Then it scrolls.
TEST(MapButtons, OnALowMapTheMenuIsOnlyAsHighAsFits) {
    for (const float height : {40.0f, 150.0f, 250.0f}) {
        const Box map{0, 60, 260, height};
        const Box menu = ff::placeMenu(map, true, 320);
        EXPECT_GE(menu.height, 0);
        EXPECT_LE(menu.height, height);
        if (menu.height > 0) {
            EXPECT_TRUE(inside(menu, map)) << height;
        }
    }
}

TEST(MapButtons, TheMenuCoversTheMapOnlyWhileItIsOpen) {
    for (const Box& map : maps()) {
        for (const bool in3D : {false, true}) {
            const Box menu = ff::placeMenu(map, in3D, kMenuContent);
            for (const float down : {1.0f, menu.height / 2, menu.height - 1}) {
                const float x = menu.x + menu.width / 2;
                const float y = menu.y + down;
                EXPECT_TRUE(ff::overMapButtons(map, in3D, true, kMenuContent, x, y)) << map.width;
                EXPECT_FALSE(ff::overMapButtons(map, in3D, false, kMenuContent, x, y)) << map.width;
            }
            // Just under it the map is free again.
            EXPECT_FALSE(ff::overMapButtons(map, in3D, true, kMenuContent, menu.x + 1,
                                            menu.y + menu.height + 1));
        }
    }
}

TEST(MapButtons, TheButtonsCoverTheMapAndTheCamerasOnlyIn3D) {
    const Box map{0, 60, 900, 800};
    const MapButtons b = ff::placeMapButtons(map);
    for (const bool open : {false, true}) {
        const auto covers = [&](const Box& box, bool in3D) {
            return ff::overMapButtons(map, in3D, open, kMenuContent, box.x + box.width / 2,
                                      box.y + box.height / 2);
        };
        EXPECT_TRUE(covers(b.menuButton, false));
        EXPECT_TRUE(covers(b.view, false));
        EXPECT_TRUE(covers(b.cameras, true));
        EXPECT_FALSE(covers(b.cameras, false));
    }
}

TEST(MapButtons, APointIsInABoxOrNot) {
    const Box box{10, 20, 30, 40};
    EXPECT_TRUE(ff::contains(box, 10, 20));
    EXPECT_TRUE(ff::contains(box, 25, 59));
    EXPECT_FALSE(ff::contains(box, 40, 30));  // the right and bottom edges are not part of it
    EXPECT_FALSE(ff::contains(box, 25, 60));
    EXPECT_FALSE(ff::contains(box, 9, 30));
}

}  // namespace
