#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

namespace qre::pricing {

enum class FiniteDifferenceScheme {
    Explicit,
    Implicit,
    CrankNicolson
};

struct FiniteDifferenceConfig {
    int spot_steps {400};
    int time_steps {800};
    Real spot_max_multiplier {4.0};
    FiniteDifferenceScheme scheme {FiniteDifferenceScheme::CrankNicolson};
};

struct FiniteDifferenceResult {
    Real price {};
    int spot_steps {};
    int time_steps {};
    Real spot_max {};
    Real spot_step_size {};
    Real time_step_size {};
    FiniteDifferenceScheme scheme {FiniteDifferenceScheme::CrankNicolson};
};

class BlackScholesFiniteDifferencePricer {
public:
    [[nodiscard]] static Real price(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const FiniteDifferenceConfig& config = {});

    [[nodiscard]] static FiniteDifferenceResult price_with_details(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const FiniteDifferenceConfig& config = {});
};

} // namespace qre::pricing
