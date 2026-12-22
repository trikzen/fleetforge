#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <numeric>
#include <random>

#include "engine/min_cost_matching.hpp"
#include "engine/strategies/auction.hpp"
#include "engine/strategies/global_auction.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

const WarehouseScenario kWarehouse;

double totalCost(const std::vector<std::vector<double>>& costs, const std::vector<int>& columnOf) {
    double total = 0;
    for (std::size_t row = 0; row < costs.size(); ++row) {
        total += columnOf[row] < 0 ? 0 : costs[row][static_cast<std::size_t>(columnOf[row])];
    }
    return total;
}

// Tries every way to pair rows with columns. Only for small tables.
double cheapestByTryingAll(const std::vector<std::vector<double>>& costs) {
    const std::size_t rows = costs.size();
    const std::size_t columns = costs[0].size();
    std::vector<int> order(std::max(rows, columns));
    std::iota(order.begin(), order.end(), 0);
    double best = std::numeric_limits<double>::infinity();
    do {
        double total = 0;
        for (std::size_t row = 0; row < rows; ++row) {
            const auto column = static_cast<std::size_t>(order[row]);
            total += column < columns ? costs[row][column] : 0;
        }
        best = std::min(best, total);
    } while (std::next_permutation(order.begin(), order.end()));
    return best;
}

TEST(MinCostMatching, IsAsCheapAsTryingEveryCombination) {
    std::mt19937 rng(1);
    for (int round = 0; round < 300; ++round) {
        const std::size_t rows = 1 + rng() % 6;
        const std::size_t columns = 1 + rng() % 6;
        std::vector<std::vector<double>> costs(rows, std::vector<double>(columns));
        for (auto& row : costs) {
            for (double& cost : row) {
                cost = static_cast<double>(rng() % 40) - 10;  // small numbers, so lots of ties
            }
        }
        const std::vector<int> columnOf = minCostMatching(costs);

        std::vector<int> used;
        for (const int column : columnOf) {
            if (column >= 0) {
                used.push_back(column);
            }
        }
        ASSERT_EQ(used.size(), std::min(rows, columns));
        std::sort(used.begin(), used.end());
        ASSERT_EQ(std::unique(used.begin(), used.end()), used.end()) << "column used twice";
        ASSERT_EQ(totalCost(costs, columnOf), cheapestByTryingAll(costs)) << "round " << round;
    }
}

TEST(MinCostMatching, EmptyTables) {
    EXPECT_TRUE(minCostMatching({}).empty());
    EXPECT_EQ(minCostMatching({{}, {}}), (std::vector<int>{-1, -1}));
}

// A corridor with a shelf in the middle (column 10) and one at the end (column 19).
const Map kCorridor = test::makeMap({"..........S........S",  //
                                     "...................."});

// Robot 0 is 3 steps from the middle shelf and 6 from the end shelf.
// Robot 1 is 5 steps from the middle shelf and 14 from the end shelf.
struct Scene {
    Order middle;
    Order end;
    std::vector<Agent> robots{2};
    std::vector<const Order*> waiting = {&middle, &end};
    std::vector<const Agent*> freeRobots = {&robots[0], &robots[1]};

    Scene() {
        middle.id = 0;
        middle.shelf = {10, 0};
        end.id = 1;
        end.shelf = {19, 0};
        robots[0].id = 0;
        robots[0].current = {13, 1};
        robots[1].id = 1;
        robots[1].current = {5, 1};
    }
    World world(std::uint64_t tick = 0) const { return {kCorridor, kWarehouse, robots, tick}; }
};

TEST(GlobalAuction, LowestTotalInsteadOfOldestOrderFirst) {
    const Scene s;
    // The plain auction gives the first order the closest robot. That leaves robot 1 with the
    // long drive: 3 + 14 = 17 steps.
    const auto plain = AuctionStrategy(0).choose(s.waiting, s.freeRobots, s.world());
    ASSERT_EQ(plain.size(), 1u);
    EXPECT_EQ(plain[0].orderId, 0);
    EXPECT_EQ(plain[0].agentId, 0);

    // Together: robot 1 takes the middle, robot 0 the end. 5 + 6 = 11 steps.
    const auto global = GlobalAuctionStrategy(0, 0).choose(s.waiting, s.freeRobots, s.world());
    ASSERT_EQ(global.size(), 2u);
    EXPECT_EQ(global[0].orderId, 0);
    EXPECT_EQ(global[0].agentId, 1);
    EXPECT_EQ(global[0].cost, 5);
    EXPECT_EQ(global[1].orderId, 1);
    EXPECT_EQ(global[1].agentId, 0);
    EXPECT_EQ(global[1].cost, 6);
    EXPECT_EQ(global[0].bids.size(), 2u);  // logged: both robots bid on it
}

TEST(GlobalAuction, OrdersThatWaitedLongGetTheirTurn) {
    Scene s;
    s.freeRobots = {&s.robots[0]};  // one robot, two orders: 3 steps or 6 steps
    s.end.createdTick = 0;
    s.middle.createdTick = 100;

    const auto shortest = GlobalAuctionStrategy(0, 0).choose(s.waiting, s.freeRobots, s.world(100));
    ASSERT_EQ(shortest.size(), 1u);
    EXPECT_EQ(shortest[0].orderId, 0);

    // 100 ticks of waiting x 0.1 = 10 steps cheaper, so 6 beats 3 now. The logged cost is still
    // the real one.
    const auto fair = GlobalAuctionStrategy(0, 0.1).choose(s.waiting, s.freeRobots, s.world(100));
    ASSERT_EQ(fair.size(), 1u);
    EXPECT_EQ(fair[0].orderId, 1);
    EXPECT_EQ(fair[0].cost, 6);
}

TEST(GlobalAuction, SkipsOrdersNobodyCanReach) {
    Scene s;
    // Broken robots on every cell next to the end shelf.
    for (const GridPos p : {GridPos{18, 0}, GridPos{19, 1}}) {
        Agent broken;
        broken.id = static_cast<int>(s.robots.size());
        broken.state = AgentState::Broken;
        broken.current = p;
        s.robots.push_back(broken);
    }
    s.freeRobots = {&s.robots[0], &s.robots[1]};  // push_back may have moved the robots
    const auto result = GlobalAuctionStrategy(0, 0).choose(s.waiting, s.freeRobots, s.world());
    ASSERT_EQ(result.size(), 1u);
    EXPECT_EQ(result[0].orderId, 0);
    EXPECT_EQ(result[0].agentId, 0);
}

// The same 100 orders on the same seeds: the global auction should finish them sooner.
TEST(GlobalAuction, FinishesARushSooner) {
    const auto ticksToFinish = [](StrategyKind strategy) {
        std::uint64_t ticks = 0;
        for (std::uint32_t seed = 1; seed <= 5; ++seed) {
            Config config = test::testConfig();
            config.seed = seed;
            config.ordersPerMinute = 0;
            config.strategy = strategy;
            Simulation sim = test::makeWarehouseSim(test::spreadOutShop(), config);
            sim.rushHour(100);
            while (!sim.orders().empty() && sim.tick() < 5000) {
                sim.step();
            }
            EXPECT_EQ(sim.ordersDelivered(), 100) << "seed " << seed;
            ticks += sim.tick();
        }
        return ticks;
    };
    EXPECT_LT(ticksToFinish(StrategyKind::GlobalAuction), ticksToFinish(StrategyKind::Auction));
}

}  // namespace
}  // namespace ff
