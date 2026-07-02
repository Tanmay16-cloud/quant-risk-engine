#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/path_dependent_options.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"

#include <cstdint>

namespace qre::pricing {

struct MonteCarloConfig {
    std::uint64_t paths {100000};
    int time_steps {252};
    std::uint64_t seed {42};
    bool antithetic_variates {true};
    bool control_variate {false};
    unsigned int worker_threads {1};
};

struct MonteCarloResult {
    Real price {};
    Real standard_error {};
    Real confidence_95_low {};
    Real confidence_95_high {};
    Real raw_standard_error {};
    Real control_variate_beta {};
    std::uint64_t paths {};
    int time_steps {};
    std::uint64_t seed {};
    bool antithetic_variates {};
    bool control_variate {};
    unsigned int worker_threads {};
    Real elapsed_seconds {};
    Real paths_per_second {};
};

class MonteCarloPricer {
public:
    [[nodiscard]] static MonteCarloResult price_european(
        const VanillaOption& option,
        const BlackScholesMarketData& market,
        const MonteCarloConfig& config = {});

    [[nodiscard]] static MonteCarloResult price_arithmetic_asian(
        const ArithmeticAsianOption& option,
        const BlackScholesMarketData& market,
        const MonteCarloConfig& config = {});

    [[nodiscard]] static MonteCarloResult price_barrier(
        const BarrierOption& option,
        const BlackScholesMarketData& market,
        const MonteCarloConfig& config = {});

    [[nodiscard]] static MonteCarloResult price_digital(
        const DigitalOption& option,
        const BlackScholesMarketData& market,
        const MonteCarloConfig& config = {});
};

} // namespace qre::pricing
