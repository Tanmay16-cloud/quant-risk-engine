#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/pricing/implied_volatility.hpp"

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
    using qre::OptionType;
    using qre::VanillaOption;
    using qre::pricing::BlackScholesPricer;
    using qre::pricing::ImpliedVolatilitySolver;

    const VanillaOption call(OptionType::Call, 100.0, 1.0);
    const VanillaOption put(OptionType::Put, 100.0, 1.0);
    const BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};

    const auto call_result = BlackScholesPricer::price_and_greeks(call, market);
    const auto put_result = BlackScholesPricer::price_and_greeks(put, market);

    require_near("call price", call_result.price, 10.450583572185565, 1.0e-10);
    require_near("put price", put_result.price, 5.573526022256971, 1.0e-10);

    require_near("call delta", call_result.greeks.delta, 0.6368306511756191, 1.0e-10);
    require_near("call gamma", call_result.greeks.gamma, 0.018762017345846895, 1.0e-10);
    require_near("call vega", call_result.greeks.vega, 37.52403469169379, 1.0e-10);
    require_near("call theta", call_result.greeks.theta, -6.414027546438197, 1.0e-10);
    require_near("call rho", call_result.greeks.rho, 53.232481545376345, 1.0e-10);

    const auto parity_left = call_result.price - put_result.price;
    const auto parity_right = market.spot - call.strike() * std::exp(-market.risk_free_rate * call.expiry_years());
    require_near("put-call parity", parity_left, parity_right, 1.0e-10);

    const auto implied = ImpliedVolatilitySolver::solve(call, market, call_result.price, 0.30);
    require_true("implied volatility converged", implied.converged);
    require_near("implied volatility recovers input vol", implied.volatility, 0.20, 1.0e-8);

    const VanillaOption expired_call(OptionType::Call, 100.0, 0.0);
    require_near("expired call payoff", BlackScholesPricer::price(expired_call, market), 0.0, 1.0e-12);

    require_throws("invalid negative spot", [] {
        const VanillaOption bad_call(OptionType::Call, 100.0, 1.0);
        const BlackScholesMarketData bad_market {-1.0, 0.05, 0.0, 0.20};
        static_cast<void>(BlackScholesPricer::price(bad_call, bad_market));
    });

    require_throws("implied volatility rejects impossible price", [&] {
        static_cast<void>(ImpliedVolatilitySolver::solve(call, market, 200.0));
    });

    if (failures == 0) {
        std::cout << "[PASS] all Black-Scholes tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

