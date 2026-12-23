#include "apps/app/axis.hpp"

#include <algorithm>
#include <cmath>

namespace ff {

Axis axisFor(double highest, double atLeast, int maxSteps) {
    const double wanted = std::max(highest, atLeast);
    for (double power = 1;; power *= 10) {
        for (const double digit : {1.0, 2.0, 5.0}) {
            const double step = digit * power;
            const double steps = std::ceil(wanted / step);
            if (steps <= maxSteps) {
                return {step, step * std::max(steps, 1.0)};
            }
        }
    }
}

}  // namespace ff
