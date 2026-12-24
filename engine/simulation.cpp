#include "engine/simulation.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "engine/strategies/make_strategy.hpp"

namespace ff {

namespace {
// Mixed with the seed to start the order generator. Any fixed number works; it only has to
// differ from what the fleet's generator gets, so the two don't produce the same numbers.
constexpr std::uint32_t kOrderStream = 1;

// std::seed_seq turns several numbers into a well-mixed starting state. It has to be a named
// variable: the generator's constructor takes it by non-const reference, and changes it.
std::mt19937 orderGenerator(std::uint32_t seed) {
    std::seed_seq mixed{seed, kOrderStream};
    return std::mt19937(mixed);
}
}  // namespace

Simulation::Simulation(Map map, std::unique_ptr<Scenario> scenario, const Config& config)
    : map_(std::move(map)),
      scenario_(std::move(scenario)),
      strategy_(makeStrategy(config.strategy, config)),
      config_(config),
      ordersPerTick_(config.ordersPerMinute / 60.0 / config.ticksPerSecond),
      areas_(map_, *scenario_),
      planner_(config.planWindowTicks, config.planAttempts),
      rng_(config.seed),
      orderRng_(orderGenerator(config.seed)) {
    bool hasShelf = false;
    bool hasDropOff = false;
    shelfAreas_.resize(static_cast<std::size_t>(map_.width() * map_.height()));
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            const GridPos cell{x, y};
            if (map_.at(x, y) == Cell::Shelf) {
                hasShelf = true;
                std::vector<int> areas = areas_.ofShelf(map_, *scenario_, cell);
                if (!areas.empty()) {
                    shelves_.push_back(cell);
                    shelfAreas_[static_cast<std::size_t>(y * map_.width() + x)] = std::move(areas);
                }
            }
            if (scenario_->isDropOffSpot(map_, cell)) {
                hasDropOff = true;
            }
            if (scenario_->isChargingSpot(map_, cell)) {
                chargers_.push_back(cell);
            }
        }
    }
    if (!hasShelf || !hasDropOff) {
        throw std::runtime_error("the map needs at least one shelf (S) and one packing station (P)");
    }
    if (shelves_.empty()) {
        throw std::runtime_error("robots can't reach any shelf (S) from a packing station (P)");
    }
    shelvesInUse_ = shelves_;
    rankShelves();
    startForecast();
    std::vector<GridPos> freeCells = startCells();
    if (static_cast<int>(freeCells.size()) < config.robotCount) {
        throw std::runtime_error("the map has fewer free cells than robots");
    }

    for (int i = 0; i < config.robotCount; ++i) {
        addRobot(freeCells);
    }
    updateShelvesInUse();
    forgetDistances();
}

namespace {

// A cell a robot may start on: one it can enter, that isn't a drop-off or a charging station.
bool canStartOn(const Map& map, const Scenario& scenario, GridPos cell) {
    return scenario.canEnter(map, cell) && !scenario.isDropOffSpot(map, cell) &&
           !scenario.isChargingSpot(map, cell);
}

}  // namespace

int Simulation::roomForRobots(const Map& map, const Scenario& scenario) {
    int room = 0;
    for (int y = 0; y < map.height(); ++y) {
        for (int x = 0; x < map.width(); ++x) {
            room += canStartOn(map, scenario, {x, y}) ? 1 : 0;
        }
    }
    return room;
}

// Where a new robot may appear: a start cell that isn't taken.
std::vector<GridPos> Simulation::startCells() const {
    std::vector<GridPos> cells;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            const GridPos cell{x, y};
            if (canStartOn(map_, *scenario_, cell) && !isOccupied(cell)) {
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
    robot.battery = config_.batterySteps;
    agents_.push_back(robot);
    std::swap(freeCells[i], freeCells.back());
    freeCells.pop_back();
}

void Simulation::step() {
    ++tick_;
    if (areas_.count() > 1) {
        updateShelvesInUse();  // a robot can change areas through a charging station between them
    }
    spawnOrders();
    updateForecast();
    sendToChargers();
    assignOrders();
    parkIdleRobots();
    if (config_.pathfinding == PathfindingKind::Cooperative) {
        moveByPlan(planFleet());
    } else {
        moveWithYieldRule();
    }
    recordJams();
    updateBatteries();
    updateTravelTimes();
    updateBreakdowns();
    updateStressTest();
}

// Orders arrive at a steady rate. backlog collects fractions, e.g. 0.067 orders per tick,
// and an order is created each time it reaches 1. Which shelf gets it is random. None is ever
// dropped: if the fleet can't keep up, the queue of waiting orders grows.
void Simulation::spawnOrders() {
    orderBacklog_ += ordersPerTick_;
    while (orderBacklog_ >= 1.0) {
        orderBacklog_ -= 1.0;
        createOrder(randomShelf());
    }
}

// On a map in several separate areas, only the shelves in areas with a robot get orders. Otherwise
// orders nobody can fetch would pile up. With no robot in any useful area nothing gets delivered
// whatever we do; then all shelves count, so there is always one to pick.
void Simulation::updateShelvesInUse() {
    std::vector<bool> hasRobot(static_cast<std::size_t>(areas_.count()), false);
    for (const Agent& agent : agents_) {
        for (const int area : areas_.ofRobot(*scenario_, agent.current)) {
            hasRobot[static_cast<std::size_t>(area)] = true;
        }
    }
    std::vector<GridPos> inUse;
    for (const GridPos shelf : shelves_) {
        const auto& areas = shelfAreas_[static_cast<std::size_t>(shelf.y * map_.width() + shelf.x)];
        if (std::any_of(areas.begin(), areas.end(),
                        [&](int area) { return hasRobot[static_cast<std::size_t>(area)]; })) {
            inUse.push_back(shelf);
        }
    }
    if (inUse.empty()) {
        inUse = shelves_;
    }
    if (inUse != shelvesInUse_) {
        shelvesInUse_ = std::move(inUse);
        updateShelfWeights();
    }
}

// A robot shut in without a packing station could pick up from a shelf in the wall round it, but
// never deliver, so it gets no orders.
bool Simulation::canDeliver(const Agent& agent) const {
    const std::vector<int> areas = areas_.ofRobot(*scenario_, agent.current);
    return std::any_of(areas.begin(), areas.end(),
                       [&](int area) { return areas_.canDeliver(area); });
}

// Any shelf in use, even one that already has an open order: looking at which shelves are busy would
// make the orders depend on how fast the fleet works, and then two strategies on the same seed
// would get different orders. Only the order generator is used, never the fleet's, for the
// same reason. Exactly one number per order, with popular shelves on or off.
GridPos Simulation::randomShelf() {
    const std::uint32_t draw = orderRng_();
    if (config_.popularShelves) {
        return popularShelf(draw);
    }
    return shelvesInUse_[static_cast<std::size_t>(draw % shelvesInUse_.size())];
}

void Simulation::createOrder(GridPos shelf) {
    Order order;
    order.id = nextOrderId_++;
    order.shelf = shelf;
    order.createdTick = tick_;
    orders_.push_back(order);
    countOrderForForecast(shelf);
    record(EventType::OrderCreated, nullptr, order.id, order.shelf);
}

void Simulation::rushHour(int count) {
    record(EventType::RushHour, nullptr, -1, {}, count);
    for (int i = 0; i < count; ++i) {
        createOrder(randomShelf());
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
    updateShelvesInUse();
    forgetDistances();  // a removed robot may have been a broken one, in the way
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
    const bool random = agent.repairAt != 0;  // set by updateBreakdowns just before
    record(EventType::RobotBroken, &agent, -1, agent.current, random ? 1 : 0);
    forgetDistances();
}

void Simulation::repairRobot(int id) {
    Agent& agent = agents_.at(static_cast<std::size_t>(id));
    agent.repairAt = 0;
    if (agent.state == AgentState::Broken) {
        agent.state = AgentState::Idle;
        agent.battery = config_.batterySteps;
        record(EventType::RobotRepaired, &agent, -1, agent.current);
        forgetDistances();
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
    agent.parking = false;
    agent.path.clear();
    agent.nextStep = 0;
}

// Waiting orders, oldest first, are offered to the free robots; the strategy picks one.
// Only the oldest `ordersOffered`: when more orders come in than the fleet can handle, they
// pile up (none are dropped, see spawnOrders), and the global auction's work grows with every
// order it is shown. With a cap, a tick stays quick however long the queue gets.
// The cap is per area (see Areas): a long queue in one can't hide the orders in another.
void Simulation::assignOrders() {
    const auto cap = static_cast<std::size_t>(std::max(1, config_.ordersOffered));
    while (true) {
        std::vector<const Order*> waiting;  // oldest first, like orders_
        std::vector<std::size_t> offered(static_cast<std::size_t>(areas_.count()), 0);
        for (const Order& order : orders_) {
            if (order.status != OrderStatus::Waiting) {
                continue;
            }
            const auto& areas =
                shelfAreas_[static_cast<std::size_t>(order.shelf.y * map_.width() + order.shelf.x)];
            if (std::any_of(areas.begin(), areas.end(), [&](int area) {
                    return offered[static_cast<std::size_t>(area)] < cap;
                })) {
                waiting.push_back(&order);
                for (const int area : areas) {
                    ++offered[static_cast<std::size_t>(area)];
                }
            }
        }
        std::vector<const Agent*> freeRobots;
        for (const Agent& agent : agents_) {
            if (agent.state == AgentState::Idle && !batteryLow(agent) && canDeliver(agent)) {
                freeRobots.push_back(&agent);
            }
        }
        if (waiting.empty() || freeRobots.empty()) {
            return;
        }

        const std::vector<Assignment> choices =
            strategy_->choose(waiting, freeRobots, World{map_, *scenario_, agents_, tick_});
        if (choices.empty()) {
            return;  // nobody can take any of them yet
        }
        for (const Assignment& choice : choices) {
            for (const Bid& bid : choice.bids) {
                record(EventType::BidPlaced, &agents_[bid.agentId], choice.orderId,
                       agents_[bid.agentId].current, bid.cost);
            }
            Agent& agent = agents_[choice.agentId];  // robot ids are their index in agents_
            Order& order = orderById(choice.orderId);
            agent.state = AgentState::ToPickup;
            agent.orderId = order.id;
            agent.parking = false;
            order.status = OrderStatus::Assigned;
            order.agentId = agent.id;
            record(EventType::OrderAssigned, &agent, order.id, agent.current, choice.cost);
            planOwnRoute(agent);
        }
    }
}

void Simulation::setStrategy(StrategyKind kind) {
    strategy_ = makeStrategy(kind, config_);  // the old strategy is deleted here, by unique_ptr
    record(EventType::StrategyChanged, nullptr, -1, {});
}

void Simulation::setPathfinding(PathfindingKind kind) {
    config_.pathfinding = kind;
    for (Agent& agent : agents_) {
        agent.blockedTicks = 0;
        planOwnRoute(agent);
    }
    record(EventType::PathfindingChanged, nullptr, -1, {}, static_cast<double>(kind));
}

// Does it have somewhere to be? For its order, to charge, out of the charging station when it
// is done there (to make room for the next one), or to wait at a busy shelf (forecasting).
bool Simulation::isGoingSomewhere(const Agent& agent) const {
    return agent.orderId != -1 || agent.state == AgentState::ToCharger ||
           (agent.state == AgentState::Idle && isOnCharger(agent)) || agent.parking;
}

// With plain A*, gives a robot that just got a new job (or none) its route. If there is no way,
// the route stays empty and moveWithYieldRule() tries again every tick. The old route has to go
// first: a finished one would look like "arrived", and an order would count as delivered.
// Cooperative A* plans everybody each tick, so there this only clears the old route.
void Simulation::planOwnRoute(Agent& agent) {
    agent.path.clear();
    agent.nextStep = 0;
    if (config_.pathfinding == PathfindingKind::PlainAStar && isGoingSomewhere(agent)) {
        planRoute(agent, false);
    }
}

// Plans the whole fleet from scratch, every tick, with the traffic as it is now.
std::vector<TimedPath> Simulation::planFleet() {
    std::vector<PlanRequest> requests;
    std::vector<int> order;
    for (const Agent& agent : agents_) {
        PlanRequest request;
        request.start = agent.current;
        request.canMove = agent.state != AgentState::Broken && !isHeldUp(agent);
        // Cut off from its goal (a broken robot in the aisle)? Then it plans as if it had no
        // job: it waits, and makes way for others.
        if (isGoingSomewhere(agent) &&
            goalOf(agent).from(agent.current) != StepsToGoal::kUnreachable) {
            request.goal = &goalOf(agent);
        }
        if (agent.state == AgentState::ToCharger) {
            request.charger = agent.charger;
        }
        requests.push_back(request);
        order.push_back(agent.id);
    }
    // Who plans first gets the best route. A robot carrying an order goes before one fetching
    // an order, because it is closer to finishing; then the oldest order; idle robots last.
    // One on its way to charge goes first too, before its battery runs out. One leaving a
    // station goes with the order fetchers: if it planned with the idle robots, an idle robot
    // parked at the station's door could plan first, stay put and keep it shut in for good.
    // One on its way to wait at a busy shelf (forecasting) has no order yet: an idle robot.
    const auto rank = [this](int id) {
        const Agent& agent = agents_[static_cast<std::size_t>(id)];
        const int group = agent.isCarrying() || agent.state == AgentState::ToCharger ? 0
                          : isGoingSomewhere(agent) && !agent.parking                ? 1
                                                                                     : 2;
        return std::tuple(group, agent.orderId, agent.id);  // compared left to right
    };
    std::sort(order.begin(), order.end(), [&](int a, int b) { return rank(a) < rank(b); });

    return planner_.plan(map_, *scenario_, requests, order);
}

// Every robot takes the first step of its plan, all at the same moment. The plans never clash,
// so there is nothing left to check here.
void Simulation::moveByPlan(const std::vector<TimedPath>& plans) {
    for (Agent& agent : agents_) {
        const TimedPath& plan = plans[static_cast<std::size_t>(agent.id)];
        const bool hasGoal = isGoingSomewhere(agent);
        // The goal from before the move: a robot that leaves a station has none after it.
        const StepsToGoal* goal = hasGoal ? &goalOf(agent) : nullptr;
        const int before = goal ? goal->from(agent.current) : 0;

        agent.previous = agent.current;
        agent.current = plan[1];

        // For the display and the log: did it have to wait, or make way for another robot?
        const bool moved = agent.current != agent.previous;
        const int after = goal ? goal->from(agent.current) : 0;
        const bool wasBlocked = agent.blocked;
        // Not "blocked" while held up by a slow step, or while idle on its way to a busy shelf:
        // nobody is waiting on those.
        agent.blocked = hasGoal && !moved && before != 0 && !isSlowed(agent) && !agent.parking;
        if (agent.blocked && !wasBlocked) {  // log when it starts waiting, not every tick
            record(EventType::RobotBlocked, &agent, agent.orderId, agent.current);
        }
        if (moved && (!hasGoal || after > before)) {
            record(EventType::RobotYielded, &agent, agent.orderId, agent.current);
        }
        // before == 0: it got its order while already standing in the right place.
        if (agent.orderId != -1 && (before == 0 || after == 0)) {
            handleArrival(agent);
        }
        showRoute(agent, plan);
    }
}

// Only writes to the log, for the stats: nothing the robots do depends on it. RobotBlocked is
// logged on the first tick of a wait, and most waits are over a tick later, so that isn't a jam yet.
void Simulation::recordJams() {
    for (Agent& agent : agents_) {
        // An idle robot on its way to a busy shelf (forecasting) holds nothing up.
        agent.waitedTicks = agent.blocked && !agent.parking ? agent.waitedTicks + 1 : 0;
        if (agent.waitedTicks == config_.jamTicks) {
            record(EventType::RobotJammed, &agent, agent.orderId, agent.current);
        }
    }
}

void Simulation::handleArrival(Agent& agent) {
    Order& order = orderById(agent.orderId);

    if (agent.state == AgentState::ToPickup) {
        order.status = OrderStatus::PickedUp;
        agent.state = AgentState::ToDropOff;
        record(EventType::PickedUp, &agent, order.id, agent.current);
        planOwnRoute(agent);
        return;
    }

    // Arrived at a packing station: the order is done.
    const int id = order.id;
    record(EventType::Delivered, &agent, id, agent.current);
    std::erase_if(orders_, [id](const Order& o) { return o.id == id; });
    ++ordersDelivered_;
    agent.state = AgentState::Idle;
    agent.orderId = -1;
    planOwnRoute(agent);  // no job, so no route
}

// How far every cell is from where this robot has to go. Only for a robot that
// isGoingSomewhere().
const StepsToGoal& Simulation::goalOf(const Agent& agent) {
    if (agent.state == AgentState::ToPickup) {
        return stepsToShelf(orderById(agent.orderId).shelf);
    }
    if (agent.state == AgentState::ToCharger) {
        return stepsToCharger(agent.charger);
    }
    if (agent.parking) {
        return stepsToShelf(agent.parkShelf);  // next to the shelf, like fetching an order there
    }
    return stepsToDropOff();  // also for one leaving a station: that is where work ends up
}

const StepsToGoal& Simulation::stepsToShelf(GridPos shelf) {
    auto& steps = cellSteps_[static_cast<std::size_t>(shelf.y * map_.width() + shelf.x)];
    if (!steps) {
        steps.emplace(map_, *scenario_, pickupSpots(shelf), brokenRobotCells(agents_));
    }
    return *steps;
}

const StepsToGoal& Simulation::stepsToDropOff() {
    if (!dropOffSteps_) {
        dropOffSteps_.emplace(map_, *scenario_, dropOffSpots(), brokenRobotCells(agents_));
    }
    return *dropOffSteps_;
}

// The scenario decides where a robot can pick up from, and where it can deliver.
std::vector<GridPos> Simulation::pickupSpots(GridPos shelf) const {
    std::vector<GridPos> spots;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            if (scenario_->isPickupSpot(map_, shelf, {x, y})) {
                spots.push_back({x, y});
            }
        }
    }
    return spots;
}

std::vector<GridPos> Simulation::dropOffSpots() const {
    std::vector<GridPos> spots;
    for (int y = 0; y < map_.height(); ++y) {
        for (int x = 0; x < map_.width(); ++x) {
            if (scenario_->isDropOffSpot(map_, {x, y})) {
                spots.push_back({x, y});
            }
        }
    }
    return spots;
}

// Call this when a robot breaks, is repaired or leaves: broken robots count as walls, so the
// distances have changed. They are worked out again when somebody needs them.
void Simulation::forgetDistances() {
    cellSteps_.assign(static_cast<std::size_t>(map_.width() * map_.height()), std::nullopt);
    dropOffSteps_.reset();
}

// Fills in agent.path, the route that is drawn and that the auction looks at: the planned
// cells without the waiting, and from the end of the plan the shortest way to the goal.
void Simulation::showRoute(Agent& agent, const TimedPath& plan) {
    agent.path.assign(1, agent.current);
    agent.nextStep = 1;
    if (!isGoingSomewhere(agent)) {
        return;
    }
    const StepsToGoal& steps = goalOf(agent);
    for (std::size_t tick = 1; tick < plan.size(); ++tick) {  // plan[1] is where it is now
        const GridPos cell = plan[tick];
        if (cell != agent.path.back()) {
            agent.path.push_back(cell);
        }
        if (steps.from(cell) == 0) {
            return;  // what it does after arriving isn't part of this trip
        }
    }
    while (steps.from(agent.path.back()) > 0) {
        const GridPos here = agent.path.back();
        for (const GridPos d : scenario_->moves()) {
            const GridPos next{here.x + d.x, here.y + d.y};
            const bool passable = steps.from(next) == 0 || !scenario_->isChargingSpot(map_, next);
            if (scenario_->canEnter(map_, next) && passable &&
                steps.from(next) == steps.from(here) - 1) {
                agent.path.push_back(next);
                break;
            }
        }
    }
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
