#include "estimation/kalman.hpp"

namespace ff {

Kalman1D::Kalman1D(double start, double startVariance, double processNoise,
                   double measurementNoise)
    : estimate_(start),
      variance_(startVariance),
      processNoise_(processNoise),
      measurementNoise_(measurementNoise) {}

void Kalman1D::predict() { variance_ += processNoise_; }

void Kalman1D::update(double measurement) {
    const double gain = variance_ / (variance_ + measurementNoise_);
    estimate_ += gain * (measurement - estimate_);
    variance_ *= 1 - gain;
}

}  // namespace ff
