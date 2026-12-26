#include <gtest/gtest.h>

#include "engine/strategies/auction.hpp"
#include "engine/strategies/nearest_robot.hpp"
#include "engine/warehouse_scenario.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

// Robot 0 is close to the shelf as the crow flies, but a wall makes its real route long.
// Robot 1 is further away in a straight line, but can drive straight there.
//   row 0:  0.........      robot 0 at (0,0)
//   row 1:  #########.
//   row 2:  S.....1...      shelf at (0,2), robot 1 at (6,2)
const Map kWallMap = test::makeMap({"..........",
                                    "#########.",
                                    "S........."});
const WarehouseScenario kWarehouse;

struct Scene {
    Agent robot0;
    Agent robot1;
    Order order;
    std::vector<const Agent*> freeRobots;

    Scene() {
        robot0.id = 0;
        robot0.current = {0, 0};
        robot1.id = 1;
        robot1.current = {6, 2};
        order.shelf = {0, 2};
        freeRobots = {&robot0, &robot1};
        robots = {robot0, robot1};
    }

    std::vector<Agent> robots;  // copies, for the World view
    World world() const { return {kWallMap, kWarehouse, robots}; }
};

// Asks a strategy about a single order. agentId is -1 if nobody gets it.
Assignment chooseOne(const Strategy& strategy, const Order& order,
                     const std::vector<const Agent*>& freeRobots, const World& world) {
    const std::vector<Assignment> result = strategy.choose({&order}, freeRobots, world);
    return result.empty() ? Assignment{} : result[0];
}

TEST(NearestRobotStrategy, PicksTheClosestInAStraightLine) {
    const Scene s;
    const Assignment a = chooseOne(NearestRobotStrategy{}, s.order, s.freeRobots, s.world());
    EXPECT_EQ(a.agentId, 0);  // 2 cells away as the crow flies, even though the wall is in the way
    EXPECT_TRUE(a.bids.empty());
}

TEST(AuctionStrategy, LowestBidWins) {
    const Scene s;
    const Assignment a = chooseOne(AuctionStrategy(0), s.order, s.freeRobots, s.world());
    ASSERT_EQ(a.bids.size(), 2u);
    EXPECT_EQ(a.bids[0].cost, 19);  // robot 0: right 9, down 2, left 8, round the wall
    EXPECT_EQ(a.bids[1].cost, 5);   // robot 1: left 5, to the cell next to the shelf
    EXPECT_EQ(a.agentId, 1);
    EXPECT_EQ(a.cost, 5);
}

TEST(AuctionStrategy, TieGoesToTheLowerId) {
    Scene s;
    s.robot0.current = {3, 2};  // 2 steps left
    s.robot1.current = {3, 2};  // same cell, same route, same bid
    const Assignment a = chooseOne(AuctionStrategy(0), s.order, s.freeRobots, s.world());
    EXPECT_EQ(a.agentId, 0);
}

TEST(AuctionStrategy, RobotThatCannotReachDoesNotBid) {
    const Map walledIn = test::makeMap({".#S..",
                                        "##..."});
    Agent trapped;
    trapped.id = 0;
    trapped.current = {0, 0};
    Order order;
    order.shelf = {2, 0};
    const std::vector<Agent> robots = {trapped};
    const Assignment a = chooseOne(AuctionStrategy(0), order, {&trapped},
                                   World{walledIn, kWarehouse, robots});
    EXPECT_TRUE(a.bids.empty());
    EXPECT_EQ(a.agentId, -1);
}

TEST(AuctionStrategy, RobotsOnTheRouteRaiseTheBid) {
    // Robot 1 drives left along row 2 towards the shelf. A busy robot 2 is parked at (3,2),
    // on that route, so robot 1's bid goes up by the penalty: 5 + 10 x 1 = 15.
    Scene s;
    Agent busy;
    busy.id = 2;
    busy.state = AgentState::ToDropOff;
    busy.current = {3, 2};
    s.robots.push_back(busy);
    const AuctionStrategy auction(10);
    EXPECT_EQ(auction.computeBid(s.robot1, s.order, s.world()), 15.0);
    // Robot 0's long way round comes back along row 2, past robot 1 and robot 2: 19 + 10 x 2.
    EXPECT_EQ(auction.computeBid(s.robot0, s.order, s.world()), 39.0);
    EXPECT_EQ(chooseOne(auction, s.order, s.freeRobots, s.world()).agentId, 1);  // 15 < 39
}

TEST(AuctionStrategy, PlannedRoutesCountToo) {
    // Same, but robot 2 is not on the route yet: it is about to drive through (2,2).
    Scene s;
    Agent busy;
    busy.id = 2;
    busy.state = AgentState::ToPickup;
    busy.current = {2, 0};
    busy.path = {{2, 0}, {2, 1}, {2, 2}};  // (2,1) is a wall in kWallMap, but only the cells count here
    busy.nextStep = 1;
    s.robots.push_back(busy);
    const AuctionStrategy auction(3);
    EXPECT_EQ(auction.computeBid(s.robot1, s.order, s.world()), 5.0 + 3.0);
}

TEST(RouteTraffic, CountsARobotOncePerCellAndNeverTheBidder) {
    Scene s;
    Agent busy;
    busy.id = 2;
    busy.current = {2, 2};
    busy.path = {{2, 2}, {3, 2}, {2, 2}, {1, 2}};  // comes back over the cell it stands on
    busy.nextStep = 1;
    s.robots.push_back(busy);
    s.robots[1].path = {{6, 2}, {5, 2}, {4, 2}, {3, 2}};
    s.robots[1].nextStep = 1;
    const RouteTraffic traffic(s.world());
    EXPECT_EQ(traffic.othersOn({2, 2}, s.robots[1]), 1);
    EXPECT_EQ(traffic.othersOn({2, 2}, s.robots[2]), 0);
    EXPECT_EQ(traffic.othersOn({3, 2}, s.robots[0]), 2);  // both drive through it
    EXPECT_EQ(traffic.othersOn({3, 2}, s.robots[1]), 1);
    EXPECT_EQ(traffic.othersOn({6, 2}, s.robots[1]), 0);  // its own cell
    EXPECT_EQ(traffic.othersOn({8, 2}, s.robots[0]), 0);
}

TEST(Simulation, AuctionBidsAndStrategySwitchesAreLogged) {
    Simulation sim = test::makeWarehouseSim(test::smallShop());
    for (int i = 0; i < 300; ++i) {
        sim.step();
    }
    sim.setStrategy(StrategyKind::NearestRobot);
    EXPECT_EQ(sim.strategy().name(), "Nearest robot");
    const std::uint64_t switchedAt = sim.tick();
    for (int i = 0; i < 300; ++i) {
        sim.step();
    }

    int bidsBefore = 0, bidsAfter = 0, switches = 0;
    for (const Event& e : sim.log().events()) {
        if (e.type == EventType::BidPlaced) {
            (e.tick <= switchedAt ? bidsBefore : bidsAfter)++;
        }
        switches += e.type == EventType::StrategyChanged ? 1 : 0;
    }
    EXPECT_GT(bidsBefore, 0);  // the auction ran and logged its bids
    EXPECT_EQ(bidsAfter, 0);   // nearest-robot holds no auctions
    EXPECT_EQ(switches, 1);
    EXPECT_GT(sim.ordersDelivered(), 0);
}

}  // namespace
}  // namespace ff
