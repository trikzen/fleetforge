#include <gtest/gtest.h>

#include <string>

#include "loaders/text_map_loader.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Every map the control panel offers must load, fit the most robots the slider allows, and
// keep delivering when it is flooded with orders.
TEST(MapPresets, EveryMapRunsWithAFullFleet) {
    const Config app;  // the real settings, because that is what we want to check here
    ASSERT_LT(app.startMap, static_cast<int>(app.maps.size()));
    for (const MapPreset& preset : app.maps) {
        Config config = test::testConfig();
        config.robotCount = app.maxRobots;
        config.ordersPerMinute = 50;
        Simulation sim = test::makeWarehouseSim(
            loadTextMap(std::string(FLEETFORGE_SOURCE_DIR) + "/" + preset.path), config);
        for (int i = 0; i < 3000; ++i) {
            sim.step();
        }
        const int before = sim.ordersDelivered();
        for (int i = 0; i < 1500; ++i) {  // 5 more minutes
            sim.step();
        }
        EXPECT_GT(sim.ordersDelivered() - before, 100) << preset.name;
    }
}

}  // namespace
}  // namespace ff
