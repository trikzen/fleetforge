#include <gtest/gtest.h>

#include <sstream>

#include "engine/run_csv.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

RunSummary twoSeeds() {
    RunSummary run;
    run.config = test::testConfig();
    run.config.startMap = 1;
    run.minutes = 20;
    SeedResult first;
    first.seed = 42;
    first.stats.created = 400;
    first.stats.delivered = 390;
    first.stats.deliveriesPerMinute = 19.5;
    first.stats.meanWaitSeconds = 12.3456;
    first.stats.meanPickupWaitSeconds = 7.5;
    first.stats.ordersPerTrip = 1.5;
    first.msPerTick = 0.01234;
    SeedResult second = first;
    second.seed = 43;
    second.stats.frozen = true;
    run.seeds = {first, second};
    return run;
}

TEST(RunCsv, OneRowPerSeed) {
    std::ostringstream out;
    writeCsv(out, twoSeeds());
    EXPECT_EQ(out.str(),
              "map,strategy,pathfinding,battery,breakdowns,popular_shelves,shelf_skew,"
              "variable_travel,slow_step_percent,forecasting,batching,max_orders_per_trip,"
              "robots,orders_per_minute,seed,minutes,plan_attempts,created,delivered,deliveries_per_minute,mean_wait_s,max_wait_s,"
              "mean_pickup_wait_s,orders_per_trip,"
              "oldest_open_s,longest_gap_s,frozen,ms_per_tick,error\n"
              "big_warehouse,auction,cooperative,off,off,off,,off,,off,off,,10,20.0,42,20.0,3,400,390,"
              "19.500,12.346,0.000,7.500,1.500,0.000,0.000,0,0.0123,\n"
              "big_warehouse,auction,cooperative,off,off,off,,off,,off,off,,10,20.0,43,20.0,3,400,390,"
              "19.500,12.346,0.000,7.500,1.500,0.000,0.000,1,0.0123,\n");
}

TEST(RunCsv, DetailsOnlyForSwitchesThatAreOn) {
    CsvRow row;
    row.map = "m";
    row.config = test::testConfig();
    row.config.popularShelves = true;
    row.config.variableTravel = true;
    row.config.batching = true;
    std::ostringstream out;
    writeCsvRow(out, row);
    EXPECT_EQ(out.str().find("m,auction,cooperative,off,off,on,1.00,on,10,off,on,3,10,"), 0u);
}

}  // namespace
}  // namespace ff
