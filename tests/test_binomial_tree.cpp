#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/binomial_tree.hpp"
#include "qre/pricing/black_scholes.hpp"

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
    using qre::pricing::BlackScholesPricer;
    using qre::pricing::CrrBinomialTreePricer;

    const BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};
    const BinomialTreeConfig fine_tree {2000};

    const VanillaOption european_call(OptionType::Call, 100.0, 1.0);
    const VanillaOption european_put(OptionType::Put, 100.0, 1.0);
    const VanillaOption american_put(OptionType::Put, 100.0, 1.0, ExerciseType::American);
    const VanillaOption american_call(OptionType::Call, 100.0, 1.0, ExerciseType::American);

    const auto bs_call = BlackScholesPricer::price(european_call, market);
    const auto bs_put = BlackScholesPricer::price(european_put, market);
    const auto tree_call = CrrBinomialTreePricer::price(european_call, market, fine_tree);
    const auto tree_put = CrrBinomialTreePricer::price(european_put, market, fine_tree);

    require_near("European call tree converges to Black-Scholes", tree_call, bs_call, 2.0e-3);
    require_near("European put tree converges to Black-Scholes", tree_put, bs_put, 2.0e-3);

    const auto american_put_price = CrrBinomialTreePricer::price(american_put, market, fine_tree);
    require_true("American put is worth at least European put", american_put_price >= tree_put);
    require_true("American put has early-exercise premium", american_put_price > bs_put);

    const auto american_call_price = CrrBinomialTreePricer::price(american_call, market, fine_tree);
    require_near("American call without dividends equals European call", american_call_price, tree_call, 1.0e-10);

    const auto expired_american_put = VanillaOption(OptionType::Put, 100.0, 0.0, ExerciseType::American);
    require_near(
        "expired American put payoff",
        CrrBinomialTreePricer::price(expired_american_put, market, BinomialTreeConfig {10}),
        0.0,
        1.0e-12);

    require_throws("binomial tree rejects zero steps", [&] {
        static_cast<void>(CrrBinomialTreePricer::price(european_call, market, BinomialTreeConfig {0}));
    });

    require_throws("Black-Scholes rejects American option", [&] {
        static_cast<void>(BlackScholesPricer::price(american_put, market));
    });

    if (failures == 0) {
        std::cout << "[PASS] all binomial tree tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}
