#include "engine/simulation.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

#include "engine/pathfinding.hpp"
#include "engine/strategies/make_strategy.hpp"

namespace ff {

Simulation::Simulation(Map map, std::unique_ptr<Scenario> scenario, const Config& config)
    : map_(std::move(map)),
      scenario_(std::move(scenario)),
      strategy_(makeStrategy(config.strategy, config)),
      config_(config),
      ordersPerTick_(config.ordersPerMinute / 60.0 / config.ticksPerSecond),
      replanAfterBlockedTicks_(config.replanAfterBlockedTicks),
      rng_(config.seed) {
    bool hasDropOff = false;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            const GridPos cell{x, y};
            if (map_.at(x, y) == Cell::Shelf) {
                shelves_.push_back(cell);
            }
            if (scenario_->isDropOffSpot(map_, cell)) {
                hasDropOff = true;
            }
        }
    }
    if (shelves_.empty() || !hasDropOff) {
        throw std::runtime_error("the map needs at least one shelf (S) and one packing station (P)");
    }
    std::vector<GridPos> freeCells = startCells();
    if (static_cast<int>(freeCells.size()) < config.robotCount) {
        throw std::runtime_error("the map has fewer free cells than robots");
    }

    for (int i = 0; i < config.robotCount; ++i) {
        addRobot(freeCells);
    }
}

// Where a new robot may appear: a cell it can enter, that isn't a drop-off or taken.
std::vector<GridPos> Simulation::startCells() const {
    std::vector<GridPos> cells;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            const GridPos cell{x, y};
            if (scenario_->canEnter(map_, cell) && !scenario_->isDropOffSpot(map_, cell) &&
                !isOccupied(cell)) {
                cells.push_back(cell);
            }
        }
    }
    return cells;
}

// Puts a new robot on a random cell from the list. Taking that cell out of the list (swap
// with the last one, then drop the last) means no two robots get the same one.
void Simulation::addRobot(std::vector<GridPos>& freeCells) {
    const std::uint32_t i = randomBelow(freeCells.size());
    Agent robot;
    robot.id = static_cast<int>(agents_.size());  // ids are always 0, 1, 2... with no gaps
    robot.current = robot.previous = freeCells[i];
    agents_.push_back(robot);
    std::swap(freeCells[i], freeCells.back());
    freeCells.pop_back();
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
        const std::vector<GridPos> freeShelves = shelvesWithoutOrder();
        if (!freeShelves.empty()) {
            createOrder(freeShelves[randomBelow(freeShelves.size())]);
        }
    }
}

std::vector<GridPos> Simulation::shelvesWithoutOrder() const {
    std::vector<GridPos> result;
    for (const GridPos shelf : shelves_) {
        const bool busy = std::any_of(orders_.begin(), orders_.end(),
                                      [shelf](const Order& o) { return o.shelf == shelf; });
        if (!busy) {
            result.push_back(shelf);
        }
    }
    return result;
}

void Simulation::createOrder(GridPos shelf) {
    Order order;
    order.id = nextOrderId_++;
    order.shelf = shelf;
    order.createdTick = tick_;
    orders_.push_back(order);
    record(EventType::OrderCreated, nullptr, order.id, order.shelf);
}

void Simulation::rushHour(int count) {
    record(EventType::RushHour, nullptr, -1, {}, count);
    for (int i = 0; i < count; ++i) {
        const std::vector<GridPos> freeShelves = shelvesWithoutOrder();
        const std::vector<GridPos>& choices = freeShelves.empty() ? shelves_ : freeShelves;
        createOrder(choices[randomBelow(choices.size())]);
    }
}

void Simulation::setOrdersPerMinute(double ordersPerMinute) {
    config_.ordersPerMinute = ordersPerMinute;
    ordersPerTick_ = ordersPerMinute / 60.0 / config_.ticksPerSecond;
    record(EventType::OrderRateChanged, nullptr, -1, {}, ordersPerMinute);
}

void Simulation::setRobotCount(int count) {
    const std::size_t wanted = static_cast<std::size_t>(std::max(0, count));
    while (agents_.size() > wanted) {
        Agent& last = agents_.back();
        releaseOrder(last);
        record(EventType::RobotRemoved, &last, -1, last.current);
        agents_.pop_back();
    }
    if (agents_.size() < wanted) {
        std::vector<GridPos> freeCells = startCells();
        while (agents_.size() < wanted && !freeCells.empty()) {
            addRobot(freeCells);
            record(EventType::RobotAdded, &agents_.back(), -1, agents_.back().current);
        }
    }
}

void Simulation::breakRobot(int id) {
    Agent& agent = agents_.at(static_cast<std::size_t>(id));  // .at() throws on a bad id
    if (agent.state == AgentState::Broken) {
        return;
    }
    releaseOrder(agent);
    agent.state = AgentState::Broken;
    agent.blocked = false;
    agent.blockedTicks = 0;
    record(EventType::RobotBroken, &agent, -1, agent.current);
}

void Simulation::repairRobot(int id) {
    Agent& agent = agents_.at(static_cast<std::size_t>(id));
    if (agent.state == AgentState::Broken) {
        agent.state = AgentState::Idle;
        record(EventType::RobotRepaired, &agent, -1, agent.current);
    }
}

void Simulation::breakRandomRobot() {
    std::vector<int> working;
    for (const Agent& agent : agents_) {
        if (agent.state != AgentState::Broken) {
            working.push_back(agent.id);
        }
    }
    if (!working.empty()) {
        breakRobot(working[randomBelow(working.size())]);
    }
}

// Takes the robot off its order, if it has one. The order waits at its shelf again, even if
// it was already on board: a replacement item gets picked by another robot.
void Simulation::releaseOrder(Agent& agent) {
    if (agent.orderId != -1) {
        Order& order = orderById(agent.orderId);
        order.status = OrderStatus::Waiting;
        order.agentId = -1;
        record(EventType::OrderReleased, &agent, order.id, order.shelf);
    }
    agent.state = AgentState::Idle;
    agent.orderId = -1;
    agent.path.clear();
    agent.nextStep = 0;
}

// Waiting orders, oldest first, are offered to the free robots; the strategy picks one.
void Simulation::assignOrders() {
    for (Order& order : orders_) {
        if (order.status != OrderStatus::Waiting) {
            continue;
        }
        std::vector<const Agent*> freeRobots;
        for (const Agent& agent : agents_) {
            if (agent.state == AgentState::Idle) {
                freeRobots.push_back(&agent);
            }
        }
        if (freeRobots.empty()) {
            return;  // nobody free; the rest wait too
        }

        // Usually once round. But the chosen robot may turn out to have no way to the shelf
        // (nearest-robot only guesses distances); then the others get their chance.
        while (!freeRobots.empty()) {
            const Assignment choice =
                strategy_->choose(order, freeRobots, World{map_, *scenario_, agents_});
            for (const Bid& bid : choice.bids) {
                record(EventType::BidPlaced, &agents_[bid.agentId], order.id,
                       agents_[bid.agentId].current, bid.cost);
            }
            if (choice.agentId < 0) {
                break;  // no robot can take it yet
            }

            Agent& agent = agents_[choice.agentId];  // robot ids are their index in agents_
            agent.state = AgentState::ToPickup;
            agent.orderId = order.id;
            if (planRoute(agent, false)) {
                order.status = OrderStatus::Assigned;
                order.agentId = agent.id;
                record(EventType::OrderAssigned, &agent, order.id, agent.current, choice.cost);
                break;
            }
            agent.state = AgentState::Idle;
            agent.orderId = -1;
            std::erase(freeRobots, &agent);
        }
    }
}

void Simulation::setStrategy(StrategyKind kind) {
    strategy_ = makeStrategy(kind, config_);  // the old strategy is deleted here, by unique_ptr
    record(EventType::StrategyChanged, nullptr, -1, {});
}

// Robots move one at a time, in id order, at most one cell per tick. A robot can follow
// right behind another, because the one in front moved first. If the next cell is taken,
// the yield rule decides what happens (see resolveBlock).
void Simulation::moveAgents() {
    // First, for every robot: where it was at the start of this tick, for smooth drawing.
    // Done in its own loop, because a robot can be pushed aside before its own turn comes.
    for (Agent& agent : agents_) {
        agent.previous = agent.current;
        agent.blocked = false;
    }
    std::vector<bool> moved(agents_.size(), false);  // index = robot id

    for (Agent& agent : agents_) {
        if (agent.state == AgentState::Idle || agent.state == AgentState::Broken ||
            moved[agent.id]) {
            continue;
        }
        if (agent.path.empty() && !planRoute(agent, false)) {
            continue;  // working but without a route (e.g. after stepping aside): try again next tick
        }
        if (!agent.hasArrived()) {
            const GridPos next = agent.path[agent.nextStep];
            if (Agent* other = agentAt(next)) {  // declare and test in one go: null = cell free
                agent.blocked = true;
                ++agent.blockedTicks;
                if (agent.blockedTicks == 1) {  // log when it starts waiting, not every tick
                    record(EventType::RobotBlocked, &agent, agent.orderId, agent.current);
                }
                // Last resort for knots the yield rule keeps retying: break the pattern with
                // one random step. The multiple means it tries again if there was no room.
                if (agent.blockedTicks % config_.shakeAfterBlockedTicks == 0 &&
                    other->state != AgentState::Broken && randomStep(agent, moved)) {
                    record(EventType::RobotYielded, &agent, agent.orderId, agent.current);
                    continue;
                }
                resolveBlock(agent, *other, moved);
                continue;
            }
            if (mustLetPass(agent, next)) {
                agent.blocked = true;
                ++agent.blockedTicks;
                continue;
            }
            agent.blockedTicks = 0;
            agent.current = next;
            ++agent.nextStep;
            moved[agent.id] = true;
        }
        if (agent.hasArrived()) {
            handleArrival(agent);
        }
    }
}

// The yield rule: `agent` wants the cell where `other` is standing.
void Simulation::resolveBlock(Agent& agent, Agent& other, std::vector<bool>& moved) {
    // 1. An idle robot is in the way: it steps aside. Working robots have right of way.
    if (other.state == AgentState::Idle) {
        if (moved[other.id]) {
            return;  // it only just got here; ask again next tick
        }
        if (stepAside(other, agent, moved)) {
            record(EventType::RobotYielded, &other, -1, other.current);
            return;  // agent drives on next tick, now that the cell is free
        }
        // No room for it to move: treat it like any other robot in the way (3).
    }

    // A broken robot won't move, so look for a way round it at once. No way round: wait for
    // the repair, and look again next tick.
    if (other.state == AgentState::Broken) {
        if (planRoute(agent, true) || planRoute(agent, false)) {
            agent.blockedTicks = 0;
            record(EventType::RobotReplanned, &agent, agent.orderId, agent.current);
        }
        return;
    }

    // 2. Head-on: each wants the other's cell. If both re-planned, they would do it on the
    //    same tick and could meet again forever, so exactly one of them gives way.
    const bool headOn = !other.hasArrived() && other.path[other.nextStep] == agent.current;
    if (headOn) {
        Agent& loser = hasRightOfWay(agent, other) ? other : agent;
        Agent& winner = (&loser == &agent) ? other : agent;  // & compares addresses: same robot?
        if (planRoute(loser, true)) {
            record(EventType::RobotYielded, &loser, loser.orderId, loser.current);
        } else if (!moved[loser.id] && stepAside(loser, winner, moved)) {
            // No way round from here: back off a cell, then plan from the new spot.
            if (!planRoute(loser, true)) {
                planRoute(loser, false);
            }
            record(EventType::RobotYielded, &loser, loser.orderId, loser.current);
        }
        loser.blockedTicks = 0;
        return;
    }

    // 3. Anything else (e.g. a queue behind a busy robot): wait, and after a few ticks
    //    look for a route round the robots in the way.
    if (agent.blockedTicks >= replanAfterBlockedTicks_ && planRoute(agent, true)) {
        agent.blockedTicks = 0;  // found a way round; it starts on it next tick
        record(EventType::RobotReplanned, &agent, agent.orderId, agent.current);
    }
}

// Makes `agent` leave its cell so `winner` can have it. Usually that is one step to a free
// neighbouring cell. If it is boxed in, the robots in its way shuffle up by one cell too, like
// people in a full lift letting someone out: idle robots, and robots that `winner` has right
// of way over. Never into winner's cell. Returns false if there is no room at all.
bool Simulation::stepAside(Agent& agent, const Agent& winner, std::vector<bool>& moved) {
    const auto isFree = [&](GridPos p) { return !isOccupied(p); };
    const auto cannotShuffle = [&](GridPos p) {
        const Agent* there = agentAt(p);
        if (there == nullptr) {
            return false;  // an empty cell is no obstacle
        }
        const bool givesWay = there->state == AgentState::Idle || hasRightOfWay(winner, *there);
        return there == &winner || there->state == AgentState::Broken || moved[there->id] ||
               !givesWay;
    };
    // The chain of cells from the robot to the nearest free one. The search looks at the
    // direct neighbours first, so nobody else moves unless they have to.
    const std::vector<GridPos> chain =
        findPathToNearest(map_, *scenario_, agent.current, isFree, cannotShuffle);
    if (chain.empty()) {
        return false;
    }
    // Move the far end first, so every robot steps into a cell that was just emptied.
    for (std::size_t i = chain.size() - 1; i > 0; --i) {
        Agent& mover = *agentAt(chain[i - 1]);
        mover.current = chain[i];
        mover.path.clear();  // the old route started from the old cell; it plans a new one
        mover.nextStep = 0;
        moved[mover.id] = true;
    }
    return true;
}

// Is a robot with right of way already waiting for this free cell? Then it goes first.
// Without this, a robot that just backed out of a doorway could slip straight back in ahead of
// the robot it made room for, and the two would repeat that forever.
bool Simulation::mustLetPass(const Agent& agent, GridPos next) const {
    return std::any_of(agents_.begin(), agents_.end(), [&](const Agent& other) {
        return other.id != agent.id && other.blockedTicks > 0 && !other.hasArrived() &&
               other.path[other.nextStep] == next && hasRightOfWay(other, agent);
    });
}

// One step to a random free neighbouring cell, forgetting the old route.
bool Simulation::randomStep(Agent& agent, std::vector<bool>& moved) {
    std::vector<GridPos> choices;
    for (const GridPos d : scenario_->moves()) {
        const GridPos cell{agent.current.x + d.x, agent.current.y + d.y};
        if (scenario_->canEnter(map_, cell) && !isOccupied(cell)) {
            choices.push_back(cell);
        }
    }
    if (choices.empty()) {
        return false;
    }
    agent.current = choices[randomBelow(choices.size())];
    agent.path.clear();
    agent.nextStep = 0;
    agent.blockedTicks = 0;
    moved[agent.id] = true;
    return true;
}

// Who goes first when two robots meet head-on: one carrying an order beats one that isn't
// (it is closer to finishing). Otherwise the lower id goes first, so the answer never changes.
bool Simulation::hasRightOfWay(const Agent& a, const Agent& b) {
    if (a.isCarrying() != b.isCarrying()) {
        return a.isCarrying();
    }
    return a.id < b.id;
}

Agent* Simulation::agentAt(GridPos cell) {
    for (Agent& agent : agents_) {
        if (agent.current == cell) {
            return &agent;
        }
    }
    return nullptr;
}

void Simulation::handleArrival(Agent& agent) {
    Order& order = orderById(agent.orderId);

    if (agent.state == AgentState::ToPickup) {
        order.status = OrderStatus::PickedUp;
        agent.state = AgentState::ToDropOff;
        record(EventType::PickedUp, &agent, order.id, agent.current);
        // Drop the finished route first. If there is no way to a packing station (a broken
        // robot in the aisle), an old route would look like "arrived" and count as delivered.
        agent.path.clear();
        agent.nextStep = 0;
        planRoute(agent, false);
        return;
    }

    // Arrived at a packing station: the order is done.
    const int id = order.id;
    record(EventType::Delivered, &agent, id, agent.current);
    std::erase_if(orders_, [id](const Order& o) { return o.id == id; });
    ++ordersDelivered_;
    agent.state = AgentState::Idle;
    agent.orderId = -1;
    agent.path.clear();
    agent.nextStep = 0;
}

// Plans the route for the robot's current job: to a cell next to its order's shelf, or to
// the nearest packing station. Broken robots always count as walls; with avoidRobots, all
// other robots do.
// Returns false, and leaves the old route alone, if there is no route.
bool Simulation::planRoute(Agent& agent, bool avoidRobots) {
    // The scenario decides what counts as "at the shelf" and "at a drop-off".
    const Scenario& scenario = *scenario_;
    const Map& map = map_;
    std::function<bool(GridPos)> isGoal;
    if (agent.state == AgentState::ToPickup) {
        const GridPos shelf = orderById(agent.orderId).shelf;
        isGoal = [&scenario, &map, shelf](GridPos p) { return scenario.isPickupSpot(map, shelf, p); };
    } else {
        isGoal = [&scenario, &map](GridPos p) { return scenario.isDropOffSpot(map, p); };
    }

    const std::vector<GridPos> broken = brokenRobotCells(agents_);
    const auto isBlocked = [&](GridPos p) {
        return avoidRobots ? isOccupied(p)
                           : std::find(broken.begin(), broken.end(), p) != broken.end();
    };

    std::vector<GridPos> path = findPathToNearest(map_, scenario, agent.current, isGoal, isBlocked);
    if (path.empty()) {
        return false;
    }
    agent.path = std::move(path);
    agent.nextStep = 1;  // path[0] is where it already is
    return true;
}

// Adds one entry to the event log. agent is a pointer so it can be nullptr ("no robot").
void Simulation::record(EventType type, const Agent* agent, int orderId, GridPos where,
                        double value) {
    log_.add({tick_, type, orderId, agent ? agent->id : -1, where, value});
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
