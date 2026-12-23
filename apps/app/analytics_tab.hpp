#pragma once

#include "apps/app/saved_runs.hpp"
#include "apps/app/widgets.hpp"
#include "engine/run_timeline.hpp"
#include "engine/simulation.hpp"
#include "raylib.h"
#include "render/theme.hpp"

namespace ff {

// Buttons of the Analytics tab that the app has to do something for.
struct AnalyticsClicks {
    bool saveRun = false;       // keep a card of the live run
    bool startHeadless = false; // run the current settings to the end, without drawing
    bool stopHeadless = false;
};

// What the headless run is doing, for the Run button and its progress bar.
struct HeadlessStatus {
    bool running = false;
    double progress = 0;  // 0 to 1
    double minutes = 0;   // how long a run is
    std::string error;    // why the last one couldn't start, or empty
};

// The Analytics page: everything under the top bar while its tab is open. Like a renderer it gets
// the simulation as const, so it can look at the run but never change it. The only thing it
// changes itself is the list of saved runs: ticking them and taking them out.
class AnalyticsTab {
public:
    AnalyticsClicks draw(Rectangle area, const Theme& theme, const Config& config,
                         const Simulation& sim, const RunTimeline& timeline, SavedRuns& saved,
                         const HeadlessStatus& headless);

private:
    enum class Page { ThisRun, CompareRuns };
    enum class Range { Recent, WholeRun };

    void drawThisRun(Rectangle area, const Config& config, const Simulation& sim,
                     const RunTimeline& timeline);

    Widgets widgets_;
    Page page_ = Page::ThisRun;
    Range range_ = Range::WholeRun;
};

// The Compare runs page (compare_page.cpp).
void drawComparePage(Rectangle area, Widgets& widgets, SavedRuns& saved,
                     const HeadlessStatus& headless, AnalyticsClicks& clicks);

}  // namespace ff
