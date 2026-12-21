#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "engine/agent.hpp"
#include "engine/config.hpp"
#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/order.hpp"

namespace ff {

// The whole simulated world. It knows nothing about windows or drawing.
class Simulation {
public:
    // Throws std::runtime_error if the map has no shelves, no packing stations,
    // or too few floor cells for the robots.
    Simulation(Map map, const Config& config);

    void step();  // advance the world by exactly one tick

    const Map& map() const { return map_; }
    const std::vector<Agent>& agents() const { return agents_; }
    const std::vector<Order>& orders() const { return orders_; }  // not yet delivered
    int ordersDelivered() const { return ordersDelivered_; }
    std::uint64_t tick() const { return tick_; }

private:
    void spawnOrders();
    void assignOrders();
    void moveAgents();
    void handleArrival(Agent& agent);
    bool planRoute(Agent& agent, bool avoidRobots);

    bool isOccupied(GridPos cell) const;
    Order& orderById(int id);
    std::uint32_t randomBelow(std::size_t n);

    Map map_;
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
