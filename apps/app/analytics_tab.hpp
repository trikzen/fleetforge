#pragma once

#include "apps/app/saved_runs.hpp"
#include "apps/app/scroll_area.hpp"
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
    bool startSeeds = false;    // the same on several seeds
    bool stopHeadless = false;
    bool exportCsv = false;     // the same on even more seeds, as a file
};

// What the headless run is doing, for the Run buttons, Export CSV and the progress bar.
struct HeadlessStatus {
    bool running = false;
    double progress = 0;  // 0 to 1
    int seed = 1;         // which seed it is on, counted from 1
    int seeds = 1;        // of how many
    double minutes = 0;   // how long a run is
    bool exporting = false;  // for Export CSV, so it won't end up in the list
    int manySeeds = 0;    // how many the Run ... seeds button does
    int exportSeeds = 0;  // and Export CSV
    std::string error;    // why the last one couldn't start, or empty
    std::string exported;  // what the last Export CSV did, or empty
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

    AnalyticsClicks drawPage(Rectangle area, const Theme& theme, const Config& config,
                             const Simulation& sim, const RunTimeline& timeline, SavedRuns& saved,
                             const HeadlessStatus& headless);

    Widgets widgets_;
    ScrollArea scroll_;
    Page page_ = Page::ThisRun;
    Range range_ = Range::WholeRun;
};

// The Compare runs page (compare_page.cpp), and the height its list needs.
float comparePageHeight(const SavedRuns& saved);
void drawComparePage(Rectangle area, Widgets& widgets, SavedRuns& saved,
                     const HeadlessStatus& headless, AnalyticsClicks& clicks);

}  // namespace ff
