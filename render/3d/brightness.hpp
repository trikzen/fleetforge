#pragma once

#include "engine/config.hpp"

namespace ff::view3d {

// The Brightness slider of the 3D view. Only numbers in and numbers out, so it can be tested
// without a window.

// In percent, 0 to 100. Day and night each keep their own.
struct Brightness {
    int day = 0;
    int night = 0;

    int& of(Shift shift) { return shift == Shift::Night ? night : day; }
    int of(Shift shift) const { return shift == Shift::Night ? night : day; }
};

// How many times brighter than its Look a shift gets. Curves, not straight lines: the eye sees a
// doubling of the light as one step, whether it was dark or bright.
// Night: of the light from the sky. 0% is the Look itself, and it only goes up.
// Day: of the exposure, as on a camera. 50% is the Look itself, lower is dimmer.
float brightnessFactor(Shift shift, int percent);

}  // namespace ff::view3d
