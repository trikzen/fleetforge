#include "apps/app/axis.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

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

std::vector<float> spreadOut(const std::vector<float>& wanted, float gap, float lowest,
                             float highest) {
    std::vector<std::size_t> order(wanted.size());
    std::iota(order.begin(), order.end(), std::size_t{0});  // 0, 1, 2...
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return wanted[a] < wanted[b]; });
    std::vector<float> placed = wanted;
    // Once upwards, pushing each one past the one before it...
    float free = lowest;
    for (const std::size_t i : order) {
        placed[i] = std::max(placed[i], free);
        free = placed[i] + gap;
    }
    // ...and once back, for what went past the end.
    free = highest;
    for (auto i = order.rbegin(); i != order.rend(); ++i) {
        placed[*i] = std::min(placed[*i], free);
        free = placed[*i] - gap;
    }
    return placed;
}

}  // namespace ff
