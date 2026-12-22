#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <vector>

#include "engine/agent.hpp"
#include "engine/config.hpp"
#include "engine/event_log.hpp"
#include "engine/fleet_planner.hpp"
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

    // Switch how robots find their way, from the next tick on. Every robot keeps its order.
    void setPathfinding(PathfindingKind kind);
    PathfindingKind pathfinding() const { return config_.pathfinding; }

    // Switch batteries on or off. Every robot starts with a full one. On a map without charging
    // stations this does nothing.
    void setBattery(bool on);
    bool batteryOn() const;
    // Random breakdowns on or off. Switching them off repairs the robots that broke at random.
    void setBreakdowns(bool on);
    bool breakdownsOn() const { return config_.breakdowns; }
    // How long a repair takes, for breakdowns from now on.
    void setRepairTicks(int ticks);
    int repairTicks() const { return config_.repairTicks; }
    // How often: one breakdown in this many steps driven, on average.
    void setStepsBetweenBreakdowns(int steps);
    int stepsBetweenBreakdowns() const { return config_.stepsBetweenBreakdowns; }

    double batteryLevel(const Agent& agent) const;  // 0 (empty) to 1 (full)
    bool batteryLow(const Agent& agent) const;      // needs to charge before its next order

    // Live controls. They act at once, between two ticks, and are logged. The same calls at
    // the same ticks give the same run, so a run with controls can still be replayed.
    void setOrdersPerMinute(double ordersPerMinute);

    // Adds robots on random free cells, or removes the ones with the highest ids. Stops early
    // if the map is full. An order held by a removed robot goes back to waiting at its shelf.
    void setRobotCount(int count);

    // Creates `count` orders at once. Shelves without an order get one first; after that
    // orders pile up on shelves, so exactly `count` are created on any map.
    void rushHour(int count);

    // A broken robot stops dead and blocks its cell. Its order goes back to waiting at its
    // shelf. Repairing makes it idle again, with a full battery.
    void breakRobot(int id);
    void repairRobot(int id);
    void breakRandomRobot();  // does nothing if every robot is already broken

    const Map& map() const { return map_; }
    const Scenario& scenario() const { return *scenario_; }
    const EventLog& log() const { return log_; }
    const std::vector<Agent>& agents() const { return agents_; }
    const std::vector<Order>& orders() const { return orders_; }  // not yet delivered
    int ordersDelivered() const { return ordersDelivered_; }
    std::uint64_t tick() const { return tick_; }

private:
    void spawnOrders();
    GridPos randomShelf();
    void createOrder(GridPos shelf);
    std::vector<GridPos> startCells() const;
    void addRobot(std::vector<GridPos>& freeCells);
    void releaseOrder(Agent& agent);
    void assignOrders();

    // Random breakdowns (engine/breakdowns.cpp)
    void updateBreakdowns();

    // Batteries (engine/battery.cpp)
    void sendToChargers();
    void updateBatteries();
    bool isRecovering(const Agent& agent) const;
    bool isOnCharger(const Agent& agent) const;
    const StepsToGoal& stepsToCharger(GridPos charger);

    // Cooperative A*
    std::vector<TimedPath> planFleet();
    void moveByPlan(const std::vector<TimedPath>& plans);
    void showRoute(Agent& agent, const TimedPath& plan);

    // Plain A* with the yield rule (engine/yield_rule.cpp)
    void moveWithYieldRule();
    bool planRoute(Agent& agent, bool avoidRobots);
    void resolveBlock(Agent& agent, Agent& other, std::vector<bool>& moved);
    bool stepAside(Agent& agent, const Agent& winner, std::vector<bool>& moved);
    bool randomStep(Agent& agent, std::vector<bool>& moved);
    bool mustLetPass(const Agent& agent, GridPos next) const;
    static bool hasRightOfWay(const Agent& a, const Agent& b);
    Agent* agentAt(GridPos cell);

    void handleArrival(Agent& agent);
    void planOwnRoute(Agent& agent);
    bool isGoingSomewhere(const Agent& agent) const;
    void record(EventType type, const Agent* agent, int orderId, GridPos where,
                double value = 0);

    const StepsToGoal& goalOf(const Agent& agent);
    const StepsToGoal& stepsToShelf(GridPos shelf);
    const StepsToGoal& stepsToDropOff();
    std::vector<GridPos> pickupSpots(GridPos shelf) const;
    std::vector<GridPos> dropOffSpots() const;
    void forgetDistances();

    bool isOccupied(GridPos cell) const;
    Order& orderById(int id);
    std::uint32_t randomBelow(std::size_t n);

    Map map_;
    std::unique_ptr<Scenario> scenario_;
    std::unique_ptr<Strategy> strategy_;
    Config config_;  // kept so a strategy switched in mid-run gets the same settings
    EventLog log_;
    double ordersPerTick_;
    std::vector<GridPos> shelves_;
    std::vector<GridPos> chargers_;
    FleetPlanner planner_;
    // Distances to each shelf, charging station and to the nearest packing station, worked out
    // when first needed.
    std::vector<std::optional<StepsToGoal>> cellSteps_;  // index = cell of the shelf or station
    std::optional<StepsToGoal> dropOffSteps_;
    std::vector<Agent> agents_;
    std::vector<Order> orders_;
    // Two random number generators, both from the config's seed. orderRng_ only picks order
    // shelves; rng_ does everything the fleet does (start cells, yield steps, breakdowns). Kept
    // apart so the orders are the same whatever the fleet does with its random numbers.
    std::mt19937 rng_;
    std::mt19937 orderRng_;
    double orderBacklog_ = 0;  // fractions of an order that are "due" but not created yet
    int nextOrderId_ = 0;
    int ordersDelivered_ = 0;
    std::uint64_t tick_ = 0;
};

}  // namespace ff
