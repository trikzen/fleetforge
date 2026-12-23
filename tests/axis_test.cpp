#include <gtest/gtest.h>

#include "apps/app/axis.hpp"

namespace ff {
namespace {

void expectAxis(const Axis& axis, double step, double top) {
    EXPECT_DOUBLE_EQ(axis.step, step);
    EXPECT_DOUBLE_EQ(axis.top, top);
}

TEST(Axis, UsesRoundStepsAndEndsAtOrAboveTheHighestValue) {
    expectAxis(axisFor(43, 10, 4), 20, 60);
    expectAxis(axisFor(60, 10, 4), 20, 60);   // exactly on a label: no empty row above it
    expectAxis(axisFor(81, 10, 4), 50, 100);  // one more than fits in 4 steps of 20
    expectAxis(axisFor(636, 10, 4), 200, 800);
}

TEST(Axis, AnEmptyChartStillGetsAScale) {
    expectAxis(axisFor(0, 10, 4), 5, 10);
    expectAxis(axisFor(0, 0, 4), 1, 1);  // never a height of 0: the chart divides by it
}

}  // namespace
}  // namespace ff
