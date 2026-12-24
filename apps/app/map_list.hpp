#pragma once

#include <string>
#include <vector>

#include "engine/config.hpp"
#include "engine/map.hpp"

namespace ff {

// Puts a map that has no file behind it in the list of maps to run, and returns its index
// (Settings::mapIndex, Config::startMap). `maps` holds the map of each entry of config.maps.
//
// A changed map is a new entry with a number after its name, "Dock 2", so saved runs on the old
// and the new one aren't mistaken for the same map. One that is already in the list is found
// again. Only the newest Config::maxAddedMaps are kept, after the maps that came with the app.
int addMap(Config& config, std::vector<Map>& maps, const std::string& name, const Map& map);

}  // namespace ff
