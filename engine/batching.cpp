// Batch orders. Off, a robot fetches one order, delivers it, and only then gets the next. On, a
// robot that has just picked up an order may fetch another one first, up to `ordersPerTrip`, and
// delivers them all at once.
//
// The strategy still decides who gets which order, for the first order of every trip. The extra
// ones are the robot's own choice, made at the shelf and not planned ahead, so it knows where it
// really is and what is really waiting. It can't take an order away from a free robot: this
// runs after assignOrders(), so what still waits then is what no free robot could take.
//
// Off, nothing here does anything and no random numbers are drawn, so a run is exactly what it was
// before. Member functions of Simulation, like engine/breakdowns.cpp.
#include <algorithm>

#include "engine/pathfinding.hpp"
#include "engine/simulation.hpp"

namespace ff {

// Robots that are on a trip with several orders finish it; they just take no more.
void Simulation::setBatching(bool on) {
    config_.batching = on;
    record(EventType::BatchingSwitched, nullptr, -1, {}, on ? 1 : 0);
}

void Simulation::setOrdersPerTrip(int count) {
    config_.ordersPerTrip = std::max(1, count);
    record(EventType::OrdersPerTripChanged, nullptr, -1, {}, config_.ordersPerTrip);
}

// For a robot that has just picked something up: sends it to one more shelf, if that is worth it.
// Returns false if it should go and deliver what it has.
bool Simulation::addToTrip(Agent& agent) {
    if (!config_.batching || static_cast<int>(agent.onBoard.size()) >= config_.ordersPerTrip ||
        batteryLow(agent)) {  // the same limit as for a new order: enough left to finish the trip
        return false;
    }
    // The cheapest detour. Every candidate replaces the same drive to the packing station, so that
    // part only matters for the question whether the best one is worth it.
    const int home = stepsToDropOff().from(agent.current);
    if (home == StepsToGoal::kUnreachable) {
        return false;
    }
    Order* best = nullptr;
    int bestSteps = 0;
    int offered = 0;
    for (Order& order : orders_) {  // oldest first
        if (order.status != OrderStatus::Waiting) {
            continue;
        }
        if (++offered > config_.ordersOffered) {
            break;  // like the strategies: a long queue must not make a tick slow
        }
        const int there = stepsToShelf(order.shelf).from(agent.current);
        const int back = stepsFromShelf(order.shelf);
        if (there == StepsToGoal::kUnreachable || back == StepsToGoal::kUnreachable) {
            continue;
        }
        // Worth it if the detour is shorter than a trip of its own, from the packing station to that
        // shelf and back.
        const int detour = there + back - home;
        if (detour >= 2 * back) {
            continue;
        }
        // Strictly shorter: on a tie the oldest order wins, so runs replay exactly.
        if (best == nullptr || there + back < bestSteps) {
            best = &order;
            bestSteps = there + back;
        }
    }
    if (best == nullptr) {
        return false;
    }
    agent.orderId = best->id;  // the state stays ToPickup
    best->status = OrderStatus::Assigned;
    best->agentId = agent.id;
    record(EventType::OrderAssigned, &agent, best->id, agent.current, bestSteps - home);
    return true;
}

// From the shelf to the nearest packing station.
int Simulation::stepsFromShelf(GridPos shelf) {
    int steps = StepsToGoal::kUnreachable;
    for (const GridPos spot : pickupSpots(map_, *scenario_, shelf)) {
        const int fromHere = stepsToDropOff().from(spot);
        if (fromHere != StepsToGoal::kUnreachable &&
            (steps == StepsToGoal::kUnreachable || fromHere < steps)) {
            steps = fromHere;
        }
    }
    return steps;
}

}  // namespace ff
