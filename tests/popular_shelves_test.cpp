#include <gtest/gtest.h>

#include <algorithm>
#include <map>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

struct Created {
    std::uint64_t tick;
    GridPos shelf;
    bool operator==(const Created&) const = default;
};

std::vector<Created> ordersOf(const Simulation& sim) {
    std::vector<Created> created;
    for (const Event& e : sim.log().events()) {
        if (e.type == EventType::OrderCreated) {
            created.push_back({e.tick, e.where});
        }
    }
    return created;
}

Simulation run(Config config, int ticks, const Map& map = test::spreadOutShop()) {
    Simulation sim = test::makeWarehouseSim(map, config);
    for (int i = 0; i < ticks; ++i) {
        sim.step();
    }
    return sim;
}

// Share of all orders that went to the busiest shelf.
double topShare(const std::vector<Created>& orders) {
    std::map<std::pair<int, int>, int> count;
    for (const Created& o : orders) {
        ++count[{o.shelf.x, o.shelf.y}];
    }
    int top = 0;
    for (const auto& [shelf, n] : count) {
        top = std::max(top, n);
    }
    return static_cast<double>(top) / static_cast<double>(orders.size());
}

TEST(PopularShelves, OffIgnoresTheSkew) {
    Config config = test::testConfig();
    config.ordersPerMinute = 120;
    Config otherSkew = config;
    otherSkew.shelfSkew = 1.7;
    EXPECT_TRUE(ordersOf(run(config, 2000)) == ordersOf(run(otherSkew, 2000)));
}

// Same number of orders at the same ticks, on or off: each order takes exactly one random number.
// Only the shelves change, and then a few shelves get far more than the rest.
TEST(PopularShelves, OnlyTheShelvesChange) {
    Config config = test::testConfig();
    config.ordersPerMinute = 300;
    Config popular = config;
    popular.popularShelves = true;
    const std::vector<Created> even = ordersOf(run(config, 5000));
    const std::vector<Created> skewed = ordersOf(run(popular, 5000));
    ASSERT_EQ(even.size(), skewed.size());
    ASSERT_GT(even.size(), 1000u);
    for (std::size_t i = 0; i < even.size(); ++i) {
        EXPECT_EQ(even[i].tick, skewed[i].tick);
    }
    // spreadOutShop has 21 shelf columns of 2 rows... whatever the count, with skew 1 the top
    // shelf's share is 1 / (1 + 1/2 + 1/3 + ...), far above an even share.
    EXPECT_LT(topShare(even), 0.03);
    EXPECT_GT(topShare(skewed), 0.15);
}

TEST(PopularShelves, SkewZeroIsEven) {
    Config config = test::testConfig();
    config.ordersPerMinute = 300;
    config.popularShelves = true;
    config.shelfSkew = 0;
    EXPECT_LT(topShare(ordersOf(run(config, 5000))), 0.03);
}

// The ranking comes from the seed only, so it is the same whatever the fleet does, and switching
// on during a run gives the same ranking as starting with it on.
TEST(PopularShelves, RankingDependsOnlyOnTheSeed) {
    Config config = test::testConfig();
    Config other = config;
    other.strategy = StrategyKind::GlobalAuction;
    other.pathfinding = PathfindingKind::PlainAStar;
    const Simulation a = run(config, 200);
    const Simulation b = run(other, 200);
    for (int y = 0; y < a.map().height(); ++y) {
        for (int x = 0; x < a.map().width(); ++x) {
            EXPECT_EQ(a.popularityRank({x, y}), b.popularityRank({x, y}));
        }
    }
    Config seed2 = config;
    seed2.seed = config.seed + 1;
    const Simulation c = run(seed2, 0);
    int differ = 0;
    for (int y = 0; y < a.map().height(); ++y) {
        for (int x = 0; x < a.map().width(); ++x) {
            differ += a.popularityRank({x, y}) != c.popularityRank({x, y}) ? 1 : 0;
        }
    }
    EXPECT_GT(differ, 0);
}

TEST(PopularShelves, SwitchingIsLogged) {
    Simulation sim = test::makeWarehouseSim(test::smallShop());
    sim.setPopularShelves(true);
    sim.setShelfSkew(1.5);
    sim.setPopularShelves(false);
    std::vector<std::pair<EventType, double>> seen;
    for (const Event& e : sim.log().events()) {
        seen.push_back({e.type, e.value});
    }
    const std::vector<std::pair<EventType, double>> expected = {
        {EventType::PopularShelvesSwitched, 1},
        {EventType::ShelfSkewChanged, 1.5},
        {EventType::PopularShelvesSwitched, 0}};
    EXPECT_EQ(seen, expected);
}

}  // namespace
}  // namespace ff
