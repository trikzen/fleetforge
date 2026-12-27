#pragma once

namespace ff::view3d {

// How sharp the 3D picture and its shadows are, and how many lamps shine at night.
enum class Quality { Lowest, Low, Medium, High };

// What you choose. Auto: the best one that still runs smoothly. The others stay as they are, also
// where that is slow. Lowest is only for Auto.
enum class QualityChoice { Auto, Low, Medium, High };

}  // namespace ff::view3d
