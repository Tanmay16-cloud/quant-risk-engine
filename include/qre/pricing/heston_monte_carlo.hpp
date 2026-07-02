#pragma once

#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/monte_carlo.hpp"

namespace qre::pricing {

class HestonMonteCarloPricer {
public:
    [[nodiscard]] static MonteCarloResult price_european(
        const VanillaOption& option,
        const HestonMarketData& market,
        const MonteCarloConfig& config = {});
};

} // namespace qre::pricing

