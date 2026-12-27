#include "render/3d/brightness.hpp"

#include <algorithm>
#include <cmath>

namespace ff::view3d {

namespace {

constexpr float kNightMost = 4.84f;  // at 100%
constexpr float kDayLeast = 0.35f;   // at 0%
constexpr float kDayMost = 1.5f;     // at 100%

}  // namespace

float brightnessFactor(Shift shift, int percent) {
    const float t = static_cast<float>(std::clamp(percent, 0, 100)) / 100;
    if (shift == Shift::Night) {
        return std::pow(kNightMost, t);
    }
    return t < 0.5f ? std::pow(kDayLeast, 1 - 2 * t) : std::pow(kDayMost, 2 * t - 1);
}

}  // namespace ff::view3d
