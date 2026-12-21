#pragma once

#include <memory>

#include "engine/config.hpp"
#include "engine/strategy.hpp"

namespace ff {

// Builds a strategy, with its settings from the config. The one place that knows every strategy.
std::unique_ptr<Strategy> makeStrategy(StrategyKind kind, const Config& config);

}  // namespace ff
