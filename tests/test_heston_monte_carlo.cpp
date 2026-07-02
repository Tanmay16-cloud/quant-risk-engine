#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/pricing/heston_monte_carlo.hpp"
#include "qre/pricing/monte_carlo.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void require_near(const std::string& name, qre::Real actual, qre::Real expected, qre::Real tolerance)
{
    if (std::abs(actual - expected) > tolerance) {
        ++failures;
        std::cerr << "[FAIL] " << name << ": expected " << expected
                  << ", actual " << actual << ", tolerance " << tolerance << '\n';
    }
}

void require_true(const std::string& name, bool condition)
{
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << name << '\n';
    }
}

void require_throws(const std::string& name, const auto& callable)
{
    try {
        callable();
        ++failures;
        std::cerr << "[FAIL] " << name << ": expected exception\n";
    } catch (const std::exception&) {
    }
}

} // namespace

int main()
{
    using qre::BlackScholesMarketData;
    using qre::ExerciseType;
    using qre::HestonMarketData;
    using qre::OptionType;
    using qre::VanillaOption;
    using qre::pricing::BlackScholesPricer;
    using qre::pricing::HestonMonteCarloPricer;
    using qre::pricing::MonteCarloConfig;

    const VanillaOption call(OptionType::Call, 100.0, 1.0);
    const VanillaOption put(OptionType::Put, 100.0, 1.0);
    const HestonMarketData constant_variance_market {
        100.0,
        0.05,
        0.0,
        0.04,
        0.04,
        1.50,
        0.0,
        -0.70
    };
    const BlackScholesMarketData bs_market {100.0, 0.05, 0.0, 0.20};
    const MonteCarloConfig config {160000, 96, 17, true, false, 1};

    const auto heston_call = HestonMonteCarloPricer::price_european(call, constant_variance_market, config);
    const auto bs_call = BlackScholesPricer::price(call, bs_market);
    require_near("Heston constant variance call matches Black-Scholes", heston_call.price, bs_call, 4.0 * heston_call.standard_error);
    require_true("Heston call has positive standard error", heston_call.standard_error > 0.0);
    require_true("Heston confidence interval contains price", heston_call.confidence_95_low <= heston_call.price && heston_call.price <= heston_call.confidence_95_high);
    require_true("Heston result preserves path count", heston_call.paths == config.paths);

    const auto heston_put = HestonMonteCarloPricer::price_european(put, constant_variance_market, config);
    const auto bs_put = BlackScholesPricer::price(put, bs_market);
    require_near("Heston constant variance put matches Black-Scholes", heston_put.price, bs_put, 4.0 * heston_put.standard_error);

    const HestonMarketData stochastic_variance_market {
        100.0,
        0.03,
        0.01,
        0.05,
        0.04,
        2.00,
        0.35,
        -0.60
    };
    const auto stochastic_call = HestonMonteCarloPricer::price_european(
        call,
        stochastic_variance_market,
        MonteCarloConfig {80000, 128, 29, true, false, 2});
    require_true("Heston stochastic variance price is positive", stochastic_call.price > 0.0);
    require_true("Heston stochastic variance price is finite", std::isfinite(stochastic_call.price));
    require_true("Heston stochastic variance uses requested workers", stochastic_call.worker_threads == 2);
    require_true("Heston stochastic variance reports throughput", stochastic_call.paths_per_second > 0.0);
    require_true("Feller condition helper identifies this parameter set", stochastic_variance_market.satisfies_feller_condition());

    const VanillaOption expired_call(OptionType::Call, 100.0, 0.0);
    const auto expired = HestonMonteCarloPricer::price_european(expired_call, constant_variance_market, config);
    require_near("Heston expired option returns intrinsic value", expired.price, 0.0, 1.0e-12);
    require_near("Heston expired option has zero standard error", expired.standard_error, 0.0, 1.0e-12);

    require_throws("Heston rejects American exercise", [&] {
        const VanillaOption american_call(OptionType::Call, 100.0, 1.0, ExerciseType::American);
        static_cast<void>(HestonMonteCarloPricer::price_european(american_call, constant_variance_market, config));
    });

    require_throws("Heston rejects negative initial variance", [&] {
        auto bad_market = constant_variance_market;
        bad_market.initial_variance = -0.01;
        static_cast<void>(HestonMonteCarloPricer::price_european(call, bad_market, config));
    });

    require_throws("Heston rejects invalid correlation", [&] {
        auto bad_market = constant_variance_market;
        bad_market.correlation = 1.01;
        static_cast<void>(HestonMonteCarloPricer::price_european(call, bad_market, config));
    });

    require_throws("Heston rejects control variates", [&] {
        static_cast<void>(HestonMonteCarloPricer::price_european(
            call,
            constant_variance_market,
            MonteCarloConfig {1000, 16, 3, true, true, 1}));
    });

    if (failures == 0) {
        std::cout << "[PASS] all Heston Monte Carlo tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

