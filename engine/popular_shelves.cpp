// Popular shelves. In a real warehouse a few products sell far more than the rest, so a few
// shelves get most of the orders. Off by default; then orders go to every shelf equally, exactly
// as before.
//
// The shelf with popularity rank r (1 = most popular) gets weight 1 / r^skew. With skew 1 and 8
// shelves, the top shelf gets 37% of the orders and the last one 5%.
#include <algorithm>
#include <cmath>
#include <random>

#include "engine/simulation.hpp"

namespace ff {

namespace {
// Its own generator, only for shuffling the ranking once at the start, so it takes no numbers
// from the fleet's or the orders' generator (see kOrderStream in simulation.cpp).
constexpr std::uint32_t kRankingStream = 2;
}  // namespace

// Which shelf is how popular: a shuffle that depends only on the seed and the map. Done always,
// on or off, so switching on during a run gives the same ranking as starting with it on.
void Simulation::rankShelves() {
    std::seed_seq mixed{config_.seed, kRankingStream};
    std::mt19937 shuffler(mixed);
    shelvesByPopularity_ = shelves_;
    // Fisher-Yates by hand: std::shuffle may differ between standard libraries, and the browser
    // build uses a different one than the desktop build.
    for (std::size_t i = shelvesByPopularity_.size(); i > 1; --i) {
        std::swap(shelvesByPopularity_[i - 1], shelvesByPopularity_[shuffler() % i]);
    }
    updateShelfWeights();
}

void Simulation::updateShelfWeights() {
    shelfWeightsUpTo_.clear();
    // Usually every shelf is in use. One that isn't gets weight 0, so it is never picked, and the
    // ranking of the others stays the same.
    const bool allInUse = shelvesInUse_.size() == shelves_.size();
    double total = 0;
    for (std::size_t rank = 1; rank <= shelvesByPopularity_.size(); ++rank) {
        const GridPos shelf = shelvesByPopularity_[rank - 1];
        if (!allInUse && std::find(shelvesInUse_.begin(), shelvesInUse_.end(), shelf) ==
                             shelvesInUse_.end()) {
            shelfWeightsUpTo_.push_back(total);
            continue;
        }
        total += 1.0 / std::pow(static_cast<double>(rank), config_.shelfSkew);
        shelfWeightsUpTo_.push_back(total);
    }
}

// Turns one random number into a shelf: a point between 0 and the total weight, and the shelf
// whose share of that range it falls in.
GridPos Simulation::popularShelf(std::uint32_t draw) const {
    const double fraction = (static_cast<double>(draw) + 0.5) / 4294967296.0;  // 0 to 1, never 1
    const double point = fraction * shelfWeightsUpTo_.back();
    // upper_bound: binary search for the first running total above the point.
    const auto it = std::upper_bound(shelfWeightsUpTo_.begin(), shelfWeightsUpTo_.end(), point);
    const auto index = std::min(static_cast<std::size_t>(it - shelfWeightsUpTo_.begin()),
                                shelvesByPopularity_.size() - 1);
    return shelvesByPopularity_[index];
}

int Simulation::popularityRank(GridPos shelf) const {
    const auto it = std::find(shelvesByPopularity_.begin(), shelvesByPopularity_.end(), shelf);
    const bool inUse =
        std::find(shelvesInUse_.begin(), shelvesInUse_.end(), shelf) != shelvesInUse_.end();
    return it == shelvesByPopularity_.end() || !inUse
               ? 0
               : static_cast<int>(it - shelvesByPopularity_.begin()) + 1;
}

void Simulation::setPopularShelves(bool on) {
    config_.popularShelves = on;
    record(EventType::PopularShelvesSwitched, nullptr, -1, {}, on ? 1 : 0);
}

void Simulation::setShelfSkew(double skew) {
    config_.shelfSkew = std::max(0.0, skew);
    updateShelfWeights();
    record(EventType::ShelfSkewChanged, nullptr, -1, {}, config_.shelfSkew);
}

}  // namespace ff
