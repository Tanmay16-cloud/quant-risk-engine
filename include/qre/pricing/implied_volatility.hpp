#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

#include <string>

namespace qre::pricing {

struct ImpliedVolatilityConfig {
    Real lower_volatility {1.0e-8};
    Real upper_volatility {5.0};
    Real tolerance {1.0e-8};
    Real minimum_vega {1.0e-8};
    int max_iterations {100};
};

struct ImpliedVolatilityResult {
    Real volatility {};
    int iterations {};
    bool converged {};
    Real price_error {};
    std::string method;
};

class ImpliedVolatilitySolver {
public:
    [[nodiscard]] static ImpliedVolatilityResult solve(
        const VanillaOption& option,
        BlackScholesMarketData market,
        Real target_price,
        Real initial_guess = 0.20,
        const ImpliedVolatilityConfig& config = {});

    [[nodiscard]] static bool is_price_inside_no_arbitrage_bounds(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        Real target_price);
};

} // namespace qre::pricing

