#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/binomial_tree.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/pricing/finite_difference.hpp"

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
    using qre::OptionType;
    using qre::VanillaOption;
    using qre::pricing::BinomialTreeConfig;
    using qre::pricing::BlackScholesFiniteDifferencePricer;
    using qre::pricing::BlackScholesPricer;
    using qre::pricing::CrrBinomialTreePricer;
    using qre::pricing::FiniteDifferenceConfig;
    using qre::pricing::FiniteDifferenceScheme;

    const BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};
    const VanillaOption european_call(OptionType::Call, 100.0, 1.0);
    const VanillaOption european_put(OptionType::Put, 100.0, 1.0);
    const VanillaOption american_put(OptionType::Put, 100.0, 1.0, ExerciseType::American);
    const VanillaOption american_call(OptionType::Call, 100.0, 1.0, ExerciseType::American);

    const auto bs_call = BlackScholesPricer::price(european_call, market);
    const auto bs_put = BlackScholesPricer::price(european_put, market);

    const FiniteDifferenceConfig cn_config {400, 800, 4.0, FiniteDifferenceScheme::CrankNicolson};
    const auto cn_call = BlackScholesFiniteDifferencePricer::price(european_call, market, cn_config);
    const auto cn_put = BlackScholesFiniteDifferencePricer::price(european_put, market, cn_config);
    require_near("Crank-Nicolson call matches Black-Scholes", cn_call, bs_call, 4.0e-2);
    require_near("Crank-Nicolson put matches Black-Scholes", cn_put, bs_put, 4.0e-2);

    const FiniteDifferenceConfig implicit_config {400, 800, 4.0, FiniteDifferenceScheme::Implicit};
    const auto implicit_call = BlackScholesFiniteDifferencePricer::price(european_call, market, implicit_config);
    require_near("Implicit finite-difference call matches Black-Scholes", implicit_call, bs_call, 8.0e-2);

    const FiniteDifferenceConfig explicit_config {80, 20000, 4.0, FiniteDifferenceScheme::Explicit};
    const auto explicit_put = BlackScholesFiniteDifferencePricer::price(european_put, market, explicit_config);
    require_near("Explicit finite-difference put matches Black-Scholes", explicit_put, bs_put, 1.5e-1);

    const auto american_put_pde = BlackScholesFiniteDifferencePricer::price(american_put, market, cn_config);
    const auto american_put_tree = CrrBinomialTreePricer::price(american_put, market, BinomialTreeConfig {2000});
    require_true("American put finite-difference price exceeds European put", american_put_pde > bs_put);
    require_near("American put finite-difference matches CRR tree", american_put_pde, american_put_tree, 8.0e-2);

    const auto american_call_pde = BlackScholesFiniteDifferencePricer::price(american_call, market, cn_config);
    require_near("American call without dividends matches European call", american_call_pde, bs_call, 4.0e-2);

    const VanillaOption expired_call(OptionType::Call, 100.0, 0.0);
    require_near(
        "expired call finite-difference payoff",
        BlackScholesFiniteDifferencePricer::price(expired_call, market, cn_config),
        0.0,
        1.0e-12);

    const auto details = BlackScholesFiniteDifferencePricer::price_with_details(european_call, market, cn_config);
    require_true("finite-difference details include spot max", details.spot_max > market.spot);
    require_true("finite-difference details include positive grid spacing", details.spot_step_size > 0.0);

    require_throws("finite-difference rejects too few spot steps", [&] {
        static_cast<void>(BlackScholesFiniteDifferencePricer::price(european_call, market, FiniteDifferenceConfig {2, 100, 4.0, FiniteDifferenceScheme::CrankNicolson}));
    });

    require_throws("finite-difference rejects zero time steps", [&] {
        static_cast<void>(BlackScholesFiniteDifferencePricer::price(european_call, market, FiniteDifferenceConfig {100, 0, 4.0, FiniteDifferenceScheme::CrankNicolson}));
    });

    if (failures == 0) {
        std::cout << "[PASS] all finite-difference tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

