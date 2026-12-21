#pragma once

#include <cstdint>
#include <memory>
#include <random>
#include <vector>

#include "engine/agent.hpp"
#include "engine/config.hpp"
#include "engine/event_log.hpp"
#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/order.hpp"
#include "engine/scenario.hpp"
#include "engine/strategy.hpp"

namespace ff {

// The whole simulated world. It knows nothing about windows or drawing.
class Simulation {
public:
    // The simulation owns the scenario (std::unique_ptr: exactly one owner, deleted with it).
    // Throws std::runtime_error if the map has no shelves, no drop-off cells,
    // or too few cells for the robots to start on.
    Simulation(Map map, std::unique_ptr<Scenario> scenario, const Config& config);

    void step();  // advance the world by exactly one tick

    // Switch how orders are handed out, from the next tick on. Orders already handed out stay.
    void setStrategy(StrategyKind kind);
    const Strategy& strategy() const { return *strategy_; }

    const Map& map() const { return map_; }
    const Scenario& scenario() const { return *scenario_; }
    const EventLog& log() const { return log_; }
    const std::vector<Agent>& agents() const { return agents_; }
    const std::vector<Order>& orders() const { return orders_; }  // not yet delivered
    int ordersDelivered() const { return ordersDelivered_; }
    std::uint64_t tick() const { return tick_; }

private:
    void spawnOrders();
    void assignOrders();
    void moveAgents();
    void handleArrival(Agent& agent);
    void record(EventType type, const Agent* agent, int orderId, GridPos where,
                double value = 0);
    bool planRoute(Agent& agent, bool avoidRobots);
    void resolveBlock(Agent& agent, Agent& other, std::vector<bool>& moved);
    bool stepAside(Agent& agent, GridPos keepClear, std::vector<bool>& moved);
    static bool hasRightOfWay(const Agent& a, const Agent& b);
    Agent* agentAt(GridPos cell);

    bool isOccupied(GridPos cell) const;
    Order& orderById(int id);
    std::uint32_t randomBelow(std::size_t n);

    Map map_;
    std::unique_ptr<Scenario> scenario_;
    std::unique_ptr<Strategy> strategy_;
    Config config_;  // kept so a strategy switched in mid-run gets the same settings
    EventLog log_;
    double ordersPerTick_;
    int replanAfterBlockedTicks_;
    std::vector<GridPos> shelves_;
    std::vector<Agent> agents_;
    std::vector<Order> orders_;
    std::mt19937 rng_;  // the one random number generator, seeded from the config
    double orderBacklog_ = 0;  // fractions of an order that are "due" but not created yet
    int nextOrderId_ = 0;
    int ordersDelivered_ = 0;
    std::uint64_t tick_ = 0;
};

}  // namespace ff
