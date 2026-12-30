#include "engine/run_csv.hpp"

#include <filesystem>
#include <iomanip>

namespace ff {

namespace {

const char* nameOf(bool on) { return on ? "on" : "off"; }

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

void writeCsvHeader(std::ostream& out) {
    out << "map,strategy,pathfinding,battery,breakdowns,popular_shelves,shelf_skew,"
           "variable_travel,slow_step_percent,forecasting,batching,max_orders_per_trip,"
           "robots,orders_per_minute,seed,minutes,plan_attempts,created,delivered,deliveries_per_minute,mean_wait_s,max_wait_s,"
           "mean_pickup_wait_s,orders_per_trip,"
           "oldest_open_s,longest_gap_s,frozen,ms_per_tick,error\n";
}

void writeCsvRow(std::ostream& out, const CsvRow& row) {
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
    out << std::setprecision(4) << row.msPerTick << ',' << row.error << '\n';
}

void writeCsv(std::ostream& out, const RunSummary& run) {
    CsvRow row;
    row.config = run.config;
    row.map = csvMapName(row.config.maps[static_cast<std::size_t>(row.config.startMap)].path);
    row.minutes = run.minutes;
    writeCsvHeader(out);
    for (const SeedResult& seed : run.seeds) {
        row.config.seed = seed.seed;
        row.stats = seed.stats;
        row.msPerTick = seed.msPerTick;
        writeCsvRow(out, row);
    }
}

}  // namespace ff
