#pragma once

#include <ostream>
#include <string>

#include "engine/config.hpp"
#include "engine/run_stats.hpp"
#include "engine/run_summary.hpp"

// One table for every run, whoever did it: batch mode and the app's Export CSV write the same
// columns, so the same Python scripts (and Excel) can read both.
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
// The header and a row for every seed of this run.
void writeCsv(std::ostream& out, const RunSummary& run);

}  // namespace ff
