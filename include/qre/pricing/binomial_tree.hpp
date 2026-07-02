#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

namespace qre::pricing {

struct BinomialTreeConfig {
    int steps {200};
};

struct BinomialTreeResult {
    Real price {};
    int steps {};
    Real up_factor {};
    Real down_factor {};
    Real risk_neutral_up_probability {};
    Real discount_factor_per_step {};
};

class CrrBinomialTreePricer {
public:
    [[nodiscard]] static Real price(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const BinomialTreeConfig& config = {});

    [[nodiscard]] static BinomialTreeResult price_with_details(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const BinomialTreeConfig& config = {});
};

} // namespace qre::pricing
