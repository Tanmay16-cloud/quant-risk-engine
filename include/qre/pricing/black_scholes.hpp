#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

namespace qre::pricing {

struct Greeks {
    Real delta {};
    Real gamma {};
    Real vega {};
    Real theta {};
    Real rho {};
};

struct BlackScholesResult {
    Real price {};
    Greeks greeks {};
};

class BlackScholesPricer {
public:
    [[nodiscard]] static Real price(
        const VanillaOption& option,
        const BlackScholesMarketData& market);

    [[nodiscard]] static Greeks greeks(
        const VanillaOption& option,
        const BlackScholesMarketData& market);

    [[nodiscard]] static BlackScholesResult price_and_greeks(
        const VanillaOption& option,
        const BlackScholesMarketData& market);

    [[nodiscard]] static Real d1(
        const VanillaOption& option,
        const BlackScholesMarketData& market);

    [[nodiscard]] static Real d2(
        const VanillaOption& option,
        const BlackScholesMarketData& market);

private:
    static void validate_european_option(const VanillaOption& option);
};

} // namespace qre::pricing
