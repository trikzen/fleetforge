#pragma once

#include "engine/run_timeline.hpp"
#include "engine/simulation.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// The Analytics page: everything under the top bar while its tab is open. View only: like a
// renderer it gets the simulation as const, so it can look at the run but never change it.
void drawAnalyticsTab(Rectangle area, const Theme& theme, const Simulation& sim,
                      const RunTimeline& timeline);

}  // namespace ff
