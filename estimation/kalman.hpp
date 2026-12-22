#pragma once

namespace ff {

// A Kalman filter for one number that changes slowly, read through noisy measurements. It knows
// nothing about robots or shelves: noisy readings in, a cleaner estimate out.
//
// It keeps two numbers: the estimate, and its variance (how unsure it is, squared). Each round:
//   1. predict(): time passes, the true value may have drifted, so it gets less sure
//      (variance += processNoise).
//   2. update(z): a measurement z comes in. The gain K = variance / (variance + measurementNoise)
//      says how much to trust it: near 1 when the estimate is unsure, near 0 when the
//      measurement is the noisy one. Then estimate += K * (z - estimate), and the variance
//      shrinks by (1 - K).
// With constant noises the gain settles to a fixed number, so in the long run this is a moving
// average whose weight was worked out from how noisy things are, instead of guessed.
class Kalman1D {
public:
    Kalman1D(double start, double startVariance, double processNoise, double measurementNoise);

    void predict();
    void update(double measurement);

    double estimate() const { return estimate_; }
    double variance() const { return variance_; }

private:
    double estimate_;
    double variance_;
    double processNoise_;
    double measurementNoise_;
};

}  // namespace ff
