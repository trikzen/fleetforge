#include "render/3d/brightness.hpp"

#include <gtest/gtest.h>

#include "engine/config.hpp"

namespace {

using ff::Shift;
using ff::view3d::Brightness;
using ff::view3d::brightnessFactor;

TEST(Brightness, NightStartsAtItsOwnLightAndOnlyGoesUp) {
    EXPECT_FLOAT_EQ(brightnessFactor(Shift::Night, 0), 1.0f);
    EXPECT_NEAR(brightnessFactor(Shift::Night, 25), 1.483f, 0.001f);
    EXPECT_NEAR(brightnessFactor(Shift::Night, 50), 2.2f, 0.001f);
    EXPECT_NEAR(brightnessFactor(Shift::Night, 100), 4.84f, 0.001f);
}

TEST(Brightness, DayHasItsOwnLightHalfway) {
    EXPECT_NEAR(brightnessFactor(Shift::Day, 0), 0.35f, 0.001f);
    EXPECT_NEAR(brightnessFactor(Shift::Day, 25), 0.592f, 0.001f);
    EXPECT_FLOAT_EQ(brightnessFactor(Shift::Day, 50), 1.0f);
    EXPECT_NEAR(brightnessFactor(Shift::Day, 100), 1.5f, 0.001f);
}

TEST(Brightness, EveryStepIsBrighterThanTheOneBefore) {
    for (const Shift shift : ff::kAllShifts) {
        for (int percent = 1; percent <= 100; ++percent) {
            EXPECT_GT(brightnessFactor(shift, percent), brightnessFactor(shift, percent - 1))
                << percent;
        }
    }
}

TEST(Brightness, OutsideTheSliderItStaysAtTheEnds) {
    for (const Shift shift : ff::kAllShifts) {
        EXPECT_FLOAT_EQ(brightnessFactor(shift, -10), brightnessFactor(shift, 0));
        EXPECT_FLOAT_EQ(brightnessFactor(shift, 110), brightnessFactor(shift, 100));
    }
}

// The real Config, not testConfig(): these defaults are what Ethan picked.
TEST(Brightness, BothShiftsStartAt25Percent) {
    const ff::Config config;
    EXPECT_EQ(config.dayBrightness, 25);
    EXPECT_EQ(config.nightBrightness, 25);
}

TEST(Brightness, DayAndNightKeepTheirOwn) {
    Brightness brightness{25, 25};
    brightness.of(Shift::Night) = 80;
    EXPECT_EQ(brightness.of(Shift::Day), 25);
    brightness.of(Shift::Day) = 10;
    EXPECT_EQ(brightness.of(Shift::Night), 80);
}

}  // namespace
