#pragma once

#include <string>

#include "engine/map.hpp"

namespace ff {

// Reads a map from a text file, one character per cell:
//   #  wall      S  shelf      .  floor      P  packing station (drop-off)
//   C  charging station               X  no access: robots may never go there
// Throws std::runtime_error, saying what is wrong and where, if it can't.
Map loadTextMap(const std::string& path);

}  // namespace ff
