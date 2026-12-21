#include "engine/simulation.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <utility>

#include "engine/pathfinding.hpp"

namespace ff {

Simulation::Simulation(Map map, const Config& config)
    : map_(std::move(map)),
      ordersPerTick_(config.ordersPerMinute / 60.0 / config.ticksPerSecond),
      replanAfterBlockedTicks_(config.replanAfterBlockedTicks),
      rng_(config.seed) {
    std::vector<GridPos> freeCells;
    bool hasPacking = false;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            const Cell cell = map_.at(x, y);
            if (cell == Cell::Shelf) {
                shelves_.push_back({x, y});
            } else if (cell == Cell::Floor) {
                freeCells.push_back({x, y});
            }
            hasPacking = hasPacking || cell == Cell::DropOff;
        }
    }
    if (shelves_.empty() || !hasPacking) {
        throw std::runtime_error("the map needs at least one shelf (S) and one packing station (P)");
    }
    if (static_cast<int>(freeCells.size()) < config.robotCount) {
        throw std::runtime_error("the map has fewer floor cells than robots");
    }

    // Put each robot on a different random floor cell. Taking the picked cell out of the
    // list (swap with the last one, then drop the last) means no two robots get the same one.
    for (int id = 0; id < config.robotCount; ++id) {
        const std::uint32_t i = randomBelow(freeCells.size());
        Agent robot;
        robot.id = id;
        robot.current = robot.previous = freeCells[i];
        agents_.push_back(robot);
        std::swap(freeCells[i], freeCells.back());
        freeCells.pop_back();
    }
}

void Simulation::step() {
    ++tick_;
    spawnOrders();
    assignOrders();
    moveAgents();
}

// Orders arrive at a steady rate. backlog collects fractions, e.g. 0.067 orders per tick,
// and an order is created each time it reaches 1. Which shelf gets it is random.
void Simulation::spawnOrders() {
    orderBacklog_ += ordersPerTick_;
    while (orderBacklog_ >= 1.0) {
        orderBacklog_ -= 1.0;

        // Only shelves without an order already. If every shelf is busy, the order is dropped.
        std::vector<GridPos> freeShelves;
        for (const GridPos shelf : shelves_) {
            const bool busy = std::any_of(orders_.begin(), orders_.end(),
                                          [shelf](const Order& o) { return o.shelf == shelf; });
            if (!busy) {
                freeShelves.push_back(shelf);
            }
        }
        if (freeShelves.empty()) {
            continue;
        }

        Order order;
        order.id = nextOrderId_++;
        order.shelf = freeShelves[randomBelow(freeShelves.size())];
        order.createdTick = tick_;
        orders_.push_back(order);
    }
}

// v0.3 rule: the oldest waiting order goes to the idle robot with the lowest id.
// (v1.0 replaces this with pluggable strategies: nearest robot, auction.)
void Simulation::assignOrders() {
    for (Order& order : orders_) {
        if (order.status != OrderStatus::Waiting) {
            continue;
        }
        for (Agent& agent : agents_) {
            if (agent.state != AgentState::Idle) {
                continue;
            }
            agent.state = AgentState::ToPickup;
            agent.orderId = order.id;
            if (!planRoute(agent, false)) {
                agent.state = AgentState::Idle;  // can't reach the shelf; try the next robot
                agent.orderId = -1;
                continue;
            }
            order.status = OrderStatus::Assigned;
            order.agentId = agent.id;
            break;
        }
    }
}

// Robots move one at a time, in id order. If the next cell is taken, the robot waits.
// A robot can follow right behind another, because the one in front moved first.
// After waiting a few ticks in a row, it looks for a route that goes round the other robots.
void Simulation::moveAgents() {
    for (Agent& agent : agents_) {
        agent.previous = agent.current;
        agent.blocked = false;
        if (agent.state == AgentState::Idle) {
            continue;
        }
        if (!agent.hasArrived()) {
            const GridPos next = agent.path[agent.nextStep];
            if (isOccupied(next)) {
                agent.blocked = true;
                ++agent.blockedTicks;
                if (agent.blockedTicks >= replanAfterBlockedTicks_ && planRoute(agent, true)) {
                    agent.blockedTicks = 0;  // found a way round; it starts on it next tick
                }
                continue;
            }
            agent.blockedTicks = 0;
            agent.current = next;
            ++agent.nextStep;
        }
        // An empty path means no route was found; the robot then stays put.
        if (agent.hasArrived() && !agent.path.empty()) {
            handleArrival(agent);
        }
    }
}

void Simulation::handleArrival(Agent& agent) {
    Order& order = orderById(agent.orderId);

    if (agent.state == AgentState::ToPickup) {
        order.status = OrderStatus::PickedUp;
        agent.state = AgentState::ToDropOff;
        planRoute(agent, false);  // if there is no route, the path is empty and it stays put
        return;
    }

    // Arrived at a packing station: the order is done.
    const int id = order.id;
    std::erase_if(orders_, [id](const Order& o) { return o.id == id; });
    ++ordersDelivered_;
    agent.state = AgentState::Idle;
    agent.orderId = -1;
    agent.path.clear();
    agent.nextStep = 0;
}

// Plans the route for the robot's current job: to a cell next to its order's shelf, or to
// the nearest packing station. With avoidRobots, cells with other robots count as walls.
// Returns false, and leaves the old route alone, if there is no route.
bool Simulation::planRoute(Agent& agent, bool avoidRobots) {
    std::function<bool(GridPos)> isGoal;
    if (agent.state == AgentState::ToPickup) {
        // Robots can't drive onto a shelf, so the goal is any cell next to it.
        const GridPos shelf = orderById(agent.orderId).shelf;
        isGoal = [shelf](GridPos p) { return std::abs(p.x - shelf.x) + std::abs(p.y - shelf.y) == 1; };
    } else {
        const Map& map = map_;
        isGoal = [&map](GridPos p) { return map.at(p.x, p.y) == Cell::DropOff; };
    }

    std::function<bool(GridPos)> isBlocked;
    if (avoidRobots) {
        isBlocked = [this](GridPos p) { return isOccupied(p); };
    }

    std::vector<GridPos> path = findPathToNearest(map_, agent.current, isGoal, isBlocked);
    if (path.empty()) {
        return false;
    }
    agent.path = std::move(path);
    agent.nextStep = 1;  // path[0] is where it already is
    return true;
}

bool Simulation::isOccupied(GridPos cell) const {
    return std::any_of(agents_.begin(), agents_.end(),
                       [cell](const Agent& a) { return a.current == cell; });
}

Order& Simulation::orderById(int id) {
    const auto it = std::find_if(orders_.begin(), orders_.end(),
                                 [id](const Order& o) { return o.id == id; });
    if (it == orders_.end()) {
        throw std::logic_error("robot refers to an order that doesn't exist");
    }
    return *it;
}

// A random whole number from 0 to n - 1.
// Plain % rather than std::uniform_int_distribution: the standard doesn't fix how
// that one works, so the browser build could get different numbers from the same seed.
std::uint32_t Simulation::randomBelow(std::size_t n) {
    return static_cast<std::uint32_t>(rng_() % n);
}

}  // namespace ff
