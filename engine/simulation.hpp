#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <vector>

#include "engine/areas.hpp"
#include "engine/agent.hpp"
#include "engine/config.hpp"
#include "engine/event_log.hpp"
#include "engine/fleet_planner.hpp"
#include "engine/grid_pos.hpp"
#include "engine/map.hpp"
#include "engine/order.hpp"
#include "engine/scenario.hpp"
#include "engine/strategy.hpp"
#include "engine/stress_test.hpp"
#include "estimation/kalman.hpp"

namespace ff {

// The whole simulated world. It knows nothing about windows or drawing.
class Simulation {
public:
    // The simulation owns the scenario (std::unique_ptr: exactly one owner, deleted with it).
    // Throws std::runtime_error if the map has no shelves, no drop-off cells, no shelf that
    // robots can reach, or too few cells for the robots to start on.
    Simulation(Map map, std::unique_ptr<Scenario> scenario, const Config& config);

    // How many robots fit on this map: the cells a robot may start on, so none that are sealed off
    // from the work (see Areas::hasWork). 0 on a map where no order can be delivered. The
    // constructor throws if Config::robotCount is more, so the app lowers its robot count to this
    // before it switches to a smaller map. `static`: it needs no simulation, only the map and the
    // rules.
    static int roomForRobots(const Map& map, const Scenario& scenario);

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
    // Random breakdowns on or off. Switching them off repairs every broken robot.
    void setBreakdowns(bool on);
    bool breakdownsOn() const { return config_.breakdowns; }
    // How long a repair takes, for robots that break from now on, at random or by breakRobot().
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

    // Adds robots on random free cells they can work from, or removes the ones with the highest
    // ids. Stops early if the map is full. An order held by a removed robot goes back to waiting at
    // its shelf.
    void setRobotCount(int count);

    // Creates `count` orders at once, on shelves picked like any other order's.
    void rushHour(int count);

    // Popular shelves: a few shelves get most of the orders. Off, every shelf is as likely.
    // skew 0 = even, 1 = the most popular shelf gets twice as many as the second, three times
    // as many as the third... (Zipf's law). Which shelves are popular depends only on the seed.
    void setPopularShelves(bool on);
    bool popularShelvesOn() const { return config_.popularShelves; }
    void setShelfSkew(double skew);
    double shelfSkew() const { return config_.shelfSkew; }
    // For drawing: 1 for the most popular shelf, 2 for the next one... (always set, on or off).
    // 0 for a shelf that gets no orders, because no robot can reach it.
    int popularityRank(GridPos shelf) const;

    // Variable travel times: each step has a `percent` chance of holding the robot up for a
    // few extra ticks. Off, every step takes one tick.
    void setVariableTravel(bool on);
    bool variableTravelOn() const { return config_.variableTravel; }
    void setSlowStepPercent(int percent);
    int slowStepPercent() const { return config_.slowStepPercent; }
    bool isSlowed(const Agent& agent) const;  // held up by a slow step this tick

    // Batch orders: a robot may fetch up to `count` orders before it delivers them, all at once.
    void setBatching(bool on);
    bool batchingOn() const { return config_.batching; }
    void setOrdersPerTrip(int count);
    int ordersPerTrip() const { return config_.ordersPerTrip; }

    // Forecasting: idle robots wait next to the shelves expected to get the most orders.
    void setForecasting(bool on);
    bool forecastingOn() const { return config_.forecasting; }
    // The estimated orders per minute for this shelf (0 for a cell that isn't a shelf). Always
    // kept up to date, on or off.
    double forecastFor(GridPos shelf) const;

    // Stress test: adds robots until deliveries per minute stop rising (engine/stress_test.cpp).
    void startStressTest();
    void stopStressTest();
    const StressTest& stressTest() const { return stress_; }

    // A broken robot stops dead and blocks its cell. Its order goes back to waiting at its
    // shelf. After repairTicks() it is repaired by itself, or at once by repairRobot(). That makes
    // it idle again, with a full battery.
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
    void updateShelvesInUse();
    bool canDeliver(const Agent& agent) const;
    void rankShelves();
    void updateShelfWeights();
    GridPos popularShelf(std::uint32_t draw) const;
    void createOrder(GridPos shelf);
    std::vector<GridPos> startCells() const;
    void addRobot(std::vector<GridPos>& freeCells);
    void releaseOrder(Agent& agent);
    void assignOrders();

    // Batch orders (engine/batching.cpp)
    bool addToTrip(Agent& agent);
    int stepsFromShelf(GridPos shelf);

    // Random breakdowns (engine/breakdowns.cpp)
    void updateBreakdowns();
    void breakDown(Agent& agent, bool random);

    // Variable travel times (engine/travel_times.cpp)
    void updateTravelTimes();
    bool isHeldUp(const Agent& agent) const;

    // Forecasting (engine/forecasting.cpp)
    void startForecast();
    void countOrderForForecast(GridPos shelf);
    void updateForecast();
    void parkIdleRobots();

    // Stress test (engine/stress_test.cpp)
    void updateStressTest();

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

    void recordJams();
    void handleArrival(Agent& agent);
    void planOwnRoute(Agent& agent);
    bool isGoingSomewhere(const Agent& agent) const;
    void record(EventType type, const Agent* agent, int orderId, GridPos where,
                double value = 0);

    const StepsToGoal& goalOf(const Agent& agent);
    const StepsToGoal& stepsToShelf(GridPos shelf);
    const StepsToGoal& stepsToDropOff();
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
    Areas areas_;
    std::vector<GridPos> shelves_;  // the ones robots can reach; the others get no orders
    std::vector<std::vector<int>> shelfAreas_;  // index = cell; empty = not one of shelves_
    std::vector<GridPos> shelvesInUse_;  // the part of shelves_ that gets orders now
    std::vector<GridPos> shelvesByPopularity_;  // most popular first
    std::vector<double> shelfWeightsUpTo_;  // running total of the weights, in that order
    // Found once, in the constructor. They can't go out of date: map_ never changes, and another map
    // (also one from the map editor) means a new Simulation.
    std::vector<GridPos> dropOffs_;
    std::vector<GridPos> chargers_;
    // Forecasting: one filter per shelf (same order as shelves_), and this window's counts.
    std::vector<int> shelfIndexByCell_;  // index = cell; -1 = not a shelf
    std::vector<Kalman1D> shelfDemand_;
    std::vector<int> shelfOrdersThisWindow_;
    std::uint64_t forecastWindowTicks_ = 1;
    std::vector<GridPos> busyShelves_;  // above-average demand, busiest first
    StressTest stress_;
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
