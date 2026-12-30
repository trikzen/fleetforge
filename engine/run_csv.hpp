#pragma once

#include <ostream>
#include <string>
#include <vector>

#include "engine/config.hpp"
#include "engine/run_stats.hpp"
#include "engine/run_summary.hpp"

// One table for every run, whoever did it. The app's Export CSV writes batch mode's columns and a few
// of its own round them, so the same Python scripts (and Excel) can read both.
namespace ff {

struct CsvRow {
    std::string map;     // see csvMapName
    Config config;       // the settings, with the seed
    double minutes = 0;  // simulated
    RunStats stats;
    double msPerTick = 0;  // computing time
    std::string error;  // why the run failed, or empty; no commas
};

// How the CSV, and batch mode's options, write these.
const char* csvName(StrategyKind kind);
const char* csvName(PathfindingKind kind);
// "maps/big_warehouse.txt" → "big_warehouse"
std::string csvMapName(const std::string& mapPath);

void writeCsvHeader(std::ostream& out);
void writeCsvRow(std::ostream& out, const CsvRow& row);

// A run with the name it has in the app.
struct NamedRun {
    std::string name;
    RunSummary summary;
};
// The app's table: a header, and a row for every seed of every run. In front of batch mode's columns
// is the run's name. After them is what only the app has: settings batch mode can't change, whether
// somebody changed the run while it was going, and the other numbers of the Compare runs page.
void writeCsv(std::ostream& out, const std::vector<NamedRun>& runs);

}  // namespace ff
