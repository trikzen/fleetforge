#include "apps/app/ui_layout.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace {

using ff::UiLayout;
using ff::WindowSize;

// About as big as the real panel, but these tests are about the rules, not about its cards.
const ff::UiNeeds kNeeds{60, 64, {620, 762}, {920, 548}};

UiLayout layoutOf(WindowSize window, int columnsNow = 2) {
    return ff::chooseLayout(window, kNeeds, columnsNow);
}

float panelWidth(const UiLayout& layout) {
    return layout.columns == 3 ? kNeeds.three.width : kNeeds.two.width;
}

float panelHeight(const UiLayout& layout) {
    return layout.columns == 3 ? kNeeds.three.height : kNeeds.two.height;
}

// The side of the map in real pixels.
float mapSide(WindowSize window, const UiLayout& layout) {
    return std::min(window.width - panelWidth(layout) * layout.scale,
                    window.height - (kNeeds.topBar + kNeeds.underMap) * layout.scale);
}

TEST(UiLayout, AWideLowWindowGetsThreeColumns) {
    for (const float ratio : {1.0f, 1.25f}) {
        const UiLayout layout = layoutOf({1902, 867, ratio, ratio});
        EXPECT_EQ(layout.columns, 3) << ratio;
        EXPECT_NEAR(layout.scale, std::max(ratio, ff::kRoomyScale), 0.001) << ratio;
    }
}

TEST(UiLayout, TheWindowTheAppOpensWithLooksAsDesigned) {
    const UiLayout layout = layoutOf({1360, 880, 1, 1});
    EXPECT_EQ(layout.columns, 2);
    EXPECT_FLOAT_EQ(layout.scale, 1);
}

// From tiny to 4K, on normal and high-resolution screens: the panel fits, and the map is never
// squeezed to less than the panel leaves it anyway.
TEST(UiLayout, WithoutZoomEverythingAlwaysFits) {
    for (const float ratio : {1.0f, 1.25f, 1.5f, 2.0f}) {
        for (float width = 700; width <= 3840; width += 37) {
            for (float height = 440; height <= 2160; height += 41) {
                for (const int before : {2, 3}) {
                    const WindowSize window{width, height, ratio, ratio};
                    const UiLayout layout = layoutOf(window, before);
                    EXPECT_LE((kNeeds.topBar + panelHeight(layout)) * layout.scale,
                              height + 1.01f * layout.scale)
                        << width << " x " << height << " at " << ratio;
                    EXPECT_GE(width / layout.scale, 1360 - 0.01f);  // the top bar
                    EXPECT_GT(mapSide(window, layout), 0.4f * std::min(width, height));
                    EXPECT_LE(layout.scale, std::max(ratio, ff::kRoomyScale) + 0.001f);
                }
            }
        }
    }
}

TEST(UiLayout, BrowserZoomMakesEverythingBiggerStepByStep) {
    for (const WindowSize start : {WindowSize{1902, 867, 1.25f, 1.25f}, {1902, 867, 1, 1},
                                   {1920, 1080, 1, 1}, {2560, 1300, 2, 2}}) {
        const float normal = layoutOf(start).scale;
        for (const float zoom : {0.5f, 0.8f, 0.9f, 1.1f, 1.25f, 1.5f}) {
            WindowSize window = start;
            window.pixelRatio *= zoom;
            const float limit = std::min(start.width / 1000, start.height / 420);
            EXPECT_NEAR(layoutOf(window).scale, std::min(normal * zoom, limit), 0.001) << zoom;
        }
    }
}

TEST(UiLayout, ZoomedInFarThereIsStillAMapNextToThePanel) {
    for (const float zoom : {1.5f, 2.0f, 3.0f, 5.0f}) {
        const WindowSize window{1902, 867, 1.25f * zoom, 1.25f};
        const UiLayout layout = layoutOf(window);
        EXPECT_EQ(layout.columns, 2) << zoom;
        EXPECT_GT(mapSide(window, layout), 300) << zoom;
    }
}

// Dragging the window's edge a few pixels to and fro must not make the cards jump each time.
TEST(UiLayout, TheColumnsDontFlickerAroundTheSwitch) {
    for (const float height : {900.0f, 1000.0f, 1100.0f, 1200.0f, 1300.0f}) {
        int columns = 2;
        float switchedAt = 0;
        for (float width = 1400; width <= 3400 && columns == 2; ++width) {
            columns = layoutOf({width, height, 1, 1}, columns).columns;
            switchedAt = width;
        }
        ASSERT_EQ(columns, 3) << height;
        for (const float back : {1.0f, 3.0f, 5.0f}) {
            EXPECT_EQ(layoutOf({switchedAt - back, height, 1, 1}, 3).columns, 3) << height;
        }
        EXPECT_EQ(layoutOf({switchedAt - 300, height, 1, 1}, 3).columns, 2) << height;
    }
}

// More switches later: the text doesn't shrink for them without end, the panel scrolls instead.
TEST(UiLayout, ManyMoreCardsDontMakeTheTextTiny) {
    ff::UiNeeds more = kNeeds;
    more.two.height = 1600;
    more.three.height = 1400;
    const UiLayout layout = ff::chooseLayout({1902, 867, 1, 1}, more, 2);
    EXPECT_NEAR(layout.scale, 867.0f / 900, 0.001);
}

TEST(UiLayout, APageThatNeedsMoreRoomGetsASmallerScale) {
    const WindowSize window{1902, 867, 1, 1};
    EXPECT_FLOAT_EQ(ff::scaleToFit(1.2f, window, 1360, 560), 1.2f);
    EXPECT_FLOAT_EQ(ff::scaleToFit(1.8f, window, 1360, 560), 1902.0f / 1360);
    EXPECT_FLOAT_EQ(ff::scaleToFit(1.8f, window, 1000, 867), 1);
}

TEST(UiLayout, ADraggedPanelNeverHidesACardOrTheMap) {
    const ff::PanelLimits limits = ff::panelLimits(1500, 320, 900);
    EXPECT_FLOAT_EQ(ff::limitPanel(-500, limits), 320);
    EXPECT_FLOAT_EQ(ff::limitPanel(700, limits), 700);
    EXPECT_FLOAT_EQ(ff::limitPanel(5000, limits), 1100);  // 400 left for the map
}

// Zoomed in far, the map is already smaller than it should be. Dragging must still not make it
// smaller, and the width the app chose must be allowed.
TEST(UiLayout, InATinyWindowTheUsualPanelStaysPossible) {
    const ff::PanelLimits limits = ff::panelLimits(1000, 320, 620);
    EXPECT_FLOAT_EQ(ff::limitPanel(620, limits), 620);
    EXPECT_FLOAT_EQ(ff::limitPanel(900, limits), 620);
}

TEST(UiLayout, TheColumnsFollowTheWidthOfThePanel) {
    EXPECT_EQ(ff::columnsThatFit(320, 320, 300), 1);
    EXPECT_EQ(ff::columnsThatFit(610, 320, 300), 1);
    EXPECT_EQ(ff::columnsThatFit(620, 320, 300), 2);
    EXPECT_EQ(ff::columnsThatFit(920, 320, 300), 3);
    EXPECT_EQ(ff::columnsThatFit(1900, 320, 300), 3);
}

}  // namespace
