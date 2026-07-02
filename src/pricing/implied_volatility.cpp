#include "qre/pricing/implied_volatility.hpp"

#include "qre/pricing/black_scholes.hpp"

#include <algorithm>
#include <cmath>

namespace qre::pricing {

namespace {

struct PriceBounds {
    Real lower {};
    Real upper {};
};

PriceBounds no_arbitrage_bounds(const VanillaOption& option, const BlackScholesMarketData& market)
{
    market.validate(false);

    const Real expiry = option.expiry_years();
    const Real discounted_spot = market.spot * std::exp(-market.dividend_yield * expiry);
    const Real discounted_strike = option.strike() * std::exp(-market.risk_free_rate * expiry);

    if (option.type() == OptionType::Call) {
        return {std::max(discounted_spot - discounted_strike, 0.0), discounted_spot};
    }

    return {std::max(discounted_strike - discounted_spot, 0.0), discounted_strike};
}

Real model_price(
    const VanillaOption& option,
    BlackScholesMarketData market,
    Real volatility)
{
    market.volatility = volatility;
    return BlackScholesPricer::price(option, market);
}

ImpliedVolatilityResult bisection(
    const VanillaOption& option,
    BlackScholesMarketData market,
    Real target_price,
    const ImpliedVolatilityConfig& config,
    int iterations_already_used)
{
    Real low = config.lower_volatility;
    Real high = config.upper_volatility;
    Real low_error = model_price(option, market, low) - target_price;
    Real high_error = model_price(option, market, high) - target_price;

    if (std::abs(low_error) <= config.tolerance) {
        return {low, iterations_already_used, true, low_error, "bisection"};
    }
    if (std::abs(high_error) <= config.tolerance) {
        return {high, iterations_already_used, true, high_error, "bisection"};
    }
    if (low_error * high_error > 0.0) {
        return {std::clamp(market.volatility, low, high), iterations_already_used, false, high_error, "bisection"};
    }

    Real mid = 0.5 * (low + high);
    Real mid_error = model_price(option, market, mid) - target_price;

    for (int iteration = iterations_already_used; iteration < config.max_iterations; ++iteration) {
        mid = 0.5 * (low + high);
        mid_error = model_price(option, market, mid) - target_price;

        if (std::abs(mid_error) <= config.tolerance || (high - low) <= config.tolerance) {
            return {mid, iteration + 1, true, mid_error, "bisection"};
        }

        if (low_error * mid_error <= 0.0) {
            high = mid;
            high_error = mid_error;
        } else {
            low = mid;
            low_error = mid_error;
        }
    }

    return {mid, config.max_iterations, false, mid_error, "bisection"};
}

} // namespace

bool ImpliedVolatilitySolver::is_price_inside_no_arbitrage_bounds(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    Real target_price)
{
    const auto bounds = no_arbitrage_bounds(option, market);
    static constexpr Real epsilon = 1.0e-10;
    return target_price >= bounds.lower - epsilon && target_price <= bounds.upper + epsilon;
}

ImpliedVolatilityResult ImpliedVolatilitySolver::solve(
    const VanillaOption& option,
    BlackScholesMarketData market,
    Real target_price,
    Real initial_guess,
    const ImpliedVolatilityConfig& config)
{
    market.validate(false);

    if (config.lower_volatility <= 0.0 || config.upper_volatility <= config.lower_volatility) {
        throw DomainError("invalid implied volatility search interval");
    }
    if (config.max_iterations <= 0) {
        throw DomainError("max_iterations must be positive");
    }
    if (!std::isfinite(target_price) || target_price < 0.0) {
        throw DomainError("target option price must be non-negative and finite");
    }
    if (!is_price_inside_no_arbitrage_bounds(option, market, target_price)) {
        throw DomainError("target price violates no-arbitrage bounds");
    }

    if (option.expiry_years() == 0.0) {
        return {0.0, 0, target_price == option.payoff(market.spot), option.payoff(market.spot) - target_price, "expiry"};
    }

    Real volatility = std::clamp(initial_guess, config.lower_volatility, config.upper_volatility);

    for (int iteration = 0; iteration < config.max_iterations; ++iteration) {
        market.volatility = volatility;
        const Real price_error = BlackScholesPricer::price(option, market) - target_price;

        if (std::abs(price_error) <= config.tolerance) {
            return {volatility, iteration + 1, true, price_error, "newton"};
        }

        const Real vega = BlackScholesPricer::greeks(option, market).vega;
        if (std::abs(vega) < config.minimum_vega) {
            return bisection(option, market, target_price, config, iteration + 1);
        }

        const Real next = volatility - price_error / vega;
        if (!std::isfinite(next) || next <= config.lower_volatility || next >= config.upper_volatility) {
            return bisection(option, market, target_price, config, iteration + 1);
        }

        volatility = next;
    }

    return bisection(option, market, target_price, config, config.max_iterations);
}

} // namespace qre::pricing

