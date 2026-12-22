#include "engine/strategies/make_strategy.hpp"

#include "engine/strategies/auction.hpp"
#include "engine/strategies/global_auction.hpp"
#include "engine/strategies/nearest_robot.hpp"

namespace ff {

std::unique_ptr<Strategy> makeStrategy(StrategyKind kind, const Config& config) {
    switch (kind) {
        case StrategyKind::NearestRobot: return std::make_unique<NearestRobotStrategy>();
        case StrategyKind::Auction:
            return std::make_unique<AuctionStrategy>(config.congestionPenalty);
        case StrategyKind::GlobalAuction:
            return std::make_unique<GlobalAuctionStrategy>(config.congestionPenalty,
                                                           config.waitingBonus);
    }
    return std::make_unique<AuctionStrategy>(config.congestionPenalty);  // can't happen; keeps the compiler happy
}

}  // namespace ff
