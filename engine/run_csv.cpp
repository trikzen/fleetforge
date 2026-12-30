#include "engine/run_csv.hpp"

#include <filesystem>
#include <iomanip>

namespace ff {

namespace {

const char* nameOf(bool on) { return on ? "on" : "off"; }

// Batch mode's columns, without the end of the line, so that writeCsv can put more after them.
constexpr const char* kColumns =
    "map,strategy,pathfinding,battery,breakdowns,popular_shelves,shelf_skew,"
    "variable_travel,slow_step_percent,forecasting,batching,max_orders_per_trip,"
    "robots,orders_per_minute,seed,minutes,plan_attempts,created,delivered,deliveries_per_minute,mean_wait_s,max_wait_s,"
    "mean_pickup_wait_s,orders_per_trip,"
    "oldest_open_s,longest_gap_s,frozen,ms_per_tick,error";

// A text with commas in it ("Global, 20 robots") goes between quotes, or it would be two columns.
// A quote inside it is written twice.
std::string quoted(const std::string& text) {
    std::string result = "\"";
    for (const char c : text) {
        result += c == '"' ? "\"\"" : std::string(1, c);
    }
    return result + "\"";
}

void writeCells(std::ostream& out, const CsvRow& row) {
    const Config& c = row.config;
    const RunStats& stats = row.stats;
    out << std::fixed << row.map << ',' << csvName(c.strategy) << ',' << csvName(c.pathfinding)
        << ',' << nameOf(c.battery) << ',' << nameOf(c.breakdowns) << ','
        << nameOf(c.popularShelves) << ',';
    if (c.popularShelves) {  // empty when off: the skew doesn't apply then
        out << std::setprecision(2) << c.shelfSkew;
    }
    out << ',' << nameOf(c.variableTravel) << ',';
    if (c.variableTravel) {
        out << c.slowStepPercent;
    }
    out << ',' << nameOf(c.forecasting) << ',' << nameOf(c.batching) << ',';
    if (c.batching) {
        out << c.ordersPerTrip;
    }
    out << ',' << c.robotCount << ',' << std::setprecision(1)
        << c.ordersPerMinute << ',' << c.seed << ',' << row.minutes << ',' << c.planAttempts << ','
        << stats.created << ',' << stats.delivered << ',' << std::setprecision(3)
        << stats.deliveriesPerMinute << ',' << stats.meanWaitSeconds << ','
        << stats.maxWaitSeconds << ',' << stats.meanPickupWaitSeconds << ','
        << stats.ordersPerTrip << ',' << stats.oldestOpenSeconds << ','
        << stats.longestGapSeconds << ',' << (stats.frozen ? 1 : 0) << ',';
    out << std::setprecision(4) << row.msPerTick << ',' << row.error;
}

}  // namespace

const char* csvName(StrategyKind kind) {
    switch (kind) {
        case StrategyKind::NearestRobot:  return "nearest";
        case StrategyKind::Auction:       return "auction";
        case StrategyKind::GlobalAuction: return "global";
    }
    return "?";
}

const char* csvName(PathfindingKind kind) {
    return kind == PathfindingKind::PlainAStar ? "plain" : "cooperative";
}

std::string csvMapName(const std::string& mapPath) {
    return std::filesystem::path(mapPath).stem().string();
}

void writeCsvHeader(std::ostream& out) { out << kColumns << '\n'; }

void writeCsvRow(std::ostream& out, const CsvRow& row) {
    writeCells(out, row);
    out << '\n';
}

void writeCsv(std::ostream& out, const std::vector<NamedRun>& runs) {
    out << "run," << kColumns
        << ",steps_between_breakdowns,repair_s,rush_hours,changed_during_run,robots_busy_percent,"
           "jams_per_minute\n";
    for (const NamedRun& run : runs) {
        const RunSummary& summary = run.summary;
        CsvRow row;
        row.config = summary.config;
        row.map = csvMapName(row.config.maps[static_cast<std::size_t>(row.config.startMap)].path);
        row.minutes = summary.minutes;
        for (const SeedResult& seed : summary.seeds) {
            row.config.seed = seed.seed;
            row.stats = seed.stats;
            row.msPerTick = seed.msPerTick;
            out << quoted(run.name) << ',';
            writeCells(out, row);
            out << ',';
            if (row.config.breakdowns) {  // empty when off, like the skew
                out << row.config.stepsBetweenBreakdowns;
            }
            // Also with breakdowns off: robots you break by hand are repaired too.
            out << ',' << std::setprecision(1) << row.config.repairTicks / row.config.ticksPerSecond
                << ',' << summary.rushHours.size() << ',' << (summary.changedDuringRun ? "yes" : "no")
                << ',' << std::setprecision(3) << 100 * seed.busyShare << ',' << seed.jamsPerMinute
                << '\n';
        }
    }
}

}  // namespace ff
