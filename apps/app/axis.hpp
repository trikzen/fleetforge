#pragma once

namespace ff {

// The labels of a chart's axis: 0, step, 2 * step... No raylib here, so it can be tested.
struct Axis {
    double step = 1;  // always a round number: 1, 2 or 5, times 1, 10, 100...
    double top = 1;   // the first label at or above the highest value
};

// The smallest round step that needs at most maxSteps steps to reach `highest`. An axis never gets
// lower than `atLeast`, so a chart that is still empty has a sensible scale too.
Axis axisFor(double highest, double atLeast, int maxSteps);

}  // namespace ff
