#include "apps/app/map_list.hpp"

#include <gtest/gtest.h>

#include <algorithm>

#include "apps/app/saved_runs.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

struct List {
    Config config = test::testConfig();
    std::vector<Map> maps{config.maps.size(), Map(3, 3)};
    int add(const std::string& name, const Map& map) { return addMap(config, maps, name, map); }
    std::string nameAt(int i) const { return config.maps[static_cast<std::size_t>(i)].name; }
};

Map mapOfWidth(int width) { return Map(width, 4); }

TEST(MapList, AChangedMapIsANewEntryAndAnUnchangedOneIsNot) {
    List list;
    const int first = list.add("Dock", mapOfWidth(5));
    EXPECT_EQ(first, 3);  // after the ones that came with the app
    EXPECT_EQ(list.nameAt(first), "Dock");
    EXPECT_EQ(list.add("Dock", mapOfWidth(5)), first);

    const int second = list.add("Dock", mapOfWidth(6));
    EXPECT_EQ(second, 4);
    EXPECT_EQ(list.nameAt(second), "Dock 2");
    EXPECT_EQ(list.maps[4], mapOfWidth(6));
    EXPECT_EQ(list.add("Dock", mapOfWidth(5)), first);  // changed back

    // The name of a map that came with the app, on other contents.
    EXPECT_EQ(list.nameAt(list.add("Small shop", mapOfWidth(7))), "Small shop 2");
    EXPECT_EQ(list.maps.size(), list.config.maps.size());
}

TEST(MapList, KeepsTheNewestAndNeverReusesANumber) {
    List list;
    list.config.maxAddedMaps = 3;
    int last = 0;
    for (int width = 5; width < 15; ++width) {
        last = list.add("Dock", mapOfWidth(width));
        EXPECT_EQ(list.maps[static_cast<std::size_t>(last)], mapOfWidth(width));
    }
    EXPECT_EQ(list.maps.size(), 6u);
    EXPECT_EQ(list.config.maps.size(), 6u);
    EXPECT_EQ(list.nameAt(0), "Small shop");
    EXPECT_EQ(list.nameAt(3), "Dock 8");
    EXPECT_EQ(list.nameAt(last), "Dock 10");
}

// Saved runs carry their own copy of the settings, so their map keeps its name.
TEST(MapList, RunsOnTwoVersionsAreNotTheSameMap) {
    List list;
    list.config.maxAddedMaps = 1;
    std::vector<SavedRun> runs(2);
    list.config.startMap = list.add("Dock", mapOfWidth(5));
    runs[0].summary.config = list.config;
    list.config.startMap = list.add("Dock", mapOfWidth(6));
    runs[1].summary.config = list.config;
    EXPECT_EQ(settingsOf(runs[0].summary)[0].value, "Dock");
    const Comparison comparison = compareRuns({&runs[0], &runs[1]});
    EXPECT_NE(comparison.different.find("Map"), std::string::npos);
}

}  // namespace
}  // namespace ff
