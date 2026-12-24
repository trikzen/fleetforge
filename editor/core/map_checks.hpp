#pragma once

#include <string>
#include <vector>

#include "engine/map.hpp"
#include "engine/scenario.hpp"

namespace ff::editor {

struct Check {
    enum class Level {
        Ok,
        Warning,  // it runs, but probably not the way you meant
        Error,    // the simulation can't start on this map
    };
    Level level;
    std::string text;
};

struct MapChecks {
    std::vector<Check> list;
    // One per cell, row after row: a shelf robots can't get to, or floor that is sealed off.
    std::vector<bool> cutOff;

    bool canRun() const;
};

// Looks for what is wrong with a map, for a fleet of this many robots. What a robot may do comes
// from the scenario and the engine's own search, so this can't disagree with the simulation.
MapChecks checkMap(const Map& map, const Scenario& scenario, int robots);

}  // namespace ff::editor
