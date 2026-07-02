#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

namespace qre::pricing {

struct TrinomialTreeConfig {
    int steps {200};
};

struct TrinomialTreeResult {
    Real price {};
    int steps {};
    Real up_factor {};
    Real down_factor {};
    Real risk_neutral_up_probability {};
    Real risk_neutral_middle_probability {};
    Real risk_neutral_down_probability {};
    Real discount_factor_per_step {};
};

class TrinomialTreePricer {
public:
    [[nodiscard]] static Real price(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const TrinomialTreeConfig& config = {});

    [[nodiscard]] static TrinomialTreeResult price_with_details(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const TrinomialTreeConfig& config = {});
};

} // namespace qre::pricing
