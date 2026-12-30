#pragma once

#include <cstdint>
#include <vector>

#include "engine/grid_pos.hpp"

namespace ff {

enum class EventType {
    OrderCreated,    // where = the shelf
    BidPlaced,       // auction: agentId bid `value` for orderId
    OrderAssigned,   // agentId = the robot that got it, value = its cost
    PickedUp,        // where = the robot's cell
    Delivered,       // where = the packing station
    RobotBlocked,    // a robot with a job started waiting to let others pass
    RobotJammed,     // it has now waited `Config::jamTicks` ticks in a row; once per wait
    RobotReplanned,  // yield rule only: a waiting robot found a route round the others
    RobotYielded,    // a robot made way: an idle one moved, or a busy one backed up
    StrategyChanged, // the assignment strategy was switched during the run
    PathfindingChanged,  // plain A* or cooperative A* was switched on during the run
    OrderReleased,   // the order lost its robot (broken or removed) and waits at its shelf again
    RobotBroken,     // agentId stopped working; value = 1 if it broke down at random
    RobotRepaired,   // agentId works again
    RobotAdded,      // agentId joined the fleet during the run
    RobotRemoved,    // agentId left the fleet during the run
    OrderRateChanged,  // value = the new orders per minute
    BatterySwitched,  // batteries were switched on (value = 1) or off (0) during the run
    ChargingStarted,  // where = the station, value = the steps that were left
    ChargingDone,    // the battery is full
    BatteryEmpty,    // agentId ran out on the way; from now on it only crawls
    BreakdownsSwitched,  // random breakdowns were switched on (value = 1) or off (0)
    RepairTimeChanged,  // value = the new repair time in ticks
    BreakdownRateChanged,  // value = the new steps between breakdowns
    RushHour,        // value = how many orders were dumped at once
    PopularShelvesSwitched,  // popular shelves were switched on (value = 1) or off (0)
    ShelfSkewChanged,  // value = the new skew
    TravelTimesSwitched,  // variable travel times were switched on (value = 1) or off (0)
    SlowStepChanged,  // value = the new chance of a slow step, in percent
    RobotSlowed,     // agentId's last step was a slow one; value = the tick it can go on
    ForecastingSwitched,  // forecasting was switched on (value = 1) or off (0)
    RobotParked,     // forecasting sent idle agentId to wait next to the shelf at `where`
    StressTestStarted,  // value = the robot count it starts from
    StressTestMeasured,  // one round done: value = deliveries per minute with today's fleet
    StressTestDone,  // value = the robot count at the peak (its round has the deliveries)
    BatchingSwitched,  // batch orders was switched on (value = 1) or off (0)
    OrdersPerTripChanged,  // value = the new most orders per trip
};

struct Event {
    std::uint64_t tick = 0;
    EventType type = EventType::OrderCreated;
    int orderId = -1;  // -1 if the event isn't about an order
    int agentId = -1;  // -1 if the event isn't about a robot
    GridPos where;
    double value = 0;  // a number that goes with the event, e.g. a bid
};

// Everything that happened, in order. The engine writes it; stats, batch mode, replay and
// CSV export only read it, so they never need to reach inside the engine.
class EventLog {
public:
    void add(const Event& event) { events_.push_back(event); }
    const std::vector<Event>& events() const { return events_; }

private:
    std::vector<Event> events_;
};

}  // namespace ff
