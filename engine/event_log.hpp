#pragma once

#include <cstdint>
#include <vector>

#include "engine/grid_pos.hpp"

namespace ff {

enum class EventType {
    OrderCreated,    // where = the shelf
    OrderAssigned,   // agentId = the robot that got it
    PickedUp,        // where = the robot's cell
    Delivered,       // where = the packing station
    RobotBlocked,    // a robot started waiting because its next cell was taken
    RobotReplanned,  // a waiting robot found a route round the robots in its way
    RobotYielded,    // a robot gave way: stepped aside, or re-planned to let another pass
};

struct Event {
    std::uint64_t tick = 0;
    EventType type = EventType::OrderCreated;
    int orderId = -1;  // -1 if the event isn't about an order
    int agentId = -1;  // -1 if the event isn't about a robot
    GridPos where;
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
