#include <gtest/gtest.h>

#include <map>

#include "engine/simulation.hpp"
#include "test_helpers.hpp"

namespace ff {
namespace {

TEST(EventLog, EveryDeliveryIsLogged) {
    Simulation sim = test::makeWarehouseSim(test::smallShop());
    for (int i = 0; i < 1500; ++i) {
        sim.step();
    }
    int delivered = 0;
    for (const Event& e : sim.log().events()) {
        delivered += e.type == EventType::Delivered ? 1 : 0;
    }
    EXPECT_GT(delivered, 0);
    EXPECT_EQ(delivered, sim.ordersDelivered());
}

TEST(EventLog, EachOrderGoesCreatedAssignedPickedUpDelivered) {
    Simulation sim = test::makeWarehouseSim(test::smallShop());
    for (int i = 0; i < 1500; ++i) {
        sim.step();
    }

    // For each order, the list of what happened to it, in log order.
    std::map<int, std::vector<EventType>> history;
    std::uint64_t lastTick = 0;
    for (const Event& e : sim.log().events()) {
        EXPECT_GE(e.tick, lastTick);  // the log is in time order
        lastTick = e.tick;
        if (e.type == EventType::OrderCreated || e.type == EventType::OrderAssigned ||
            e.type == EventType::PickedUp || e.type == EventType::Delivered) {
            history[e.orderId].push_back(e.type);
        }
    }

    const std::vector<EventType> fullLife = {EventType::OrderCreated, EventType::OrderAssigned,
                                             EventType::PickedUp, EventType::Delivered};
    for (const auto& [orderId, events] : history) {
        // Orders still open at the end have only the start of this list.
        ASSERT_LE(events.size(), fullLife.size()) << "order " << orderId;
        for (std::size_t i = 0; i < events.size(); ++i) {
            EXPECT_EQ(events[i], fullLife[i]) << "order " << orderId << ", event " << i;
        }
    }
}

TEST(EventLog, BlockedReplannedAndYieldedEventsNameARobot) {
    Config busy = test::testConfig();
    busy.ordersPerMinute = 60;  // enough traffic that robots get in each other's way
    Simulation sim = test::makeWarehouseSim(test::smallShop(), busy);
    for (int i = 0; i < 3000; ++i) {
        sim.step();
    }
    int blocked = 0;
    for (const Event& e : sim.log().events()) {
        if (e.type == EventType::RobotBlocked || e.type == EventType::RobotReplanned ||
            e.type == EventType::RobotYielded) {
            ++blocked;
            EXPECT_GE(e.agentId, 0);
        }
    }
    EXPECT_GT(blocked, 0);
}

}  // namespace
}  // namespace ff
