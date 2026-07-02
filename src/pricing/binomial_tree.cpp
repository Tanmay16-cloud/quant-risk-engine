#include "qre/pricing/binomial_tree.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace qre::pricing {

namespace {

void validate_config(const BinomialTreeConfig& config)
{
    if (config.steps <= 0) {
        throw DomainError("binomial tree steps must be positive");
    }
}

} // namespace

Real CrrBinomialTreePricer::price(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const BinomialTreeConfig& config)
{
    return price_with_details(option, market, config).price;
}

BinomialTreeResult CrrBinomialTreePricer::price_with_details(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const BinomialTreeConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        return {option.payoff(market.spot), config.steps, 1.0, 1.0, 0.0, 1.0};
    }

    const Real dt = expiry / static_cast<Real>(config.steps);
    const Real sqrt_dt = std::sqrt(dt);
    const Real up = std::exp(market.volatility * sqrt_dt);
    const Real down = 1.0 / up;
    const Real growth = std::exp((market.risk_free_rate - market.dividend_yield) * dt);
    const Real discount = std::exp(-market.risk_free_rate * dt);
    const Real probability_up = (growth - down) / (up - down);

    if (probability_up < 0.0 || probability_up > 1.0 || !std::isfinite(probability_up)) {
        throw DomainError("CRR risk-neutral probability is outside [0, 1]");
    }

    std::vector<Real> node_values(static_cast<std::size_t>(config.steps) + 1U);

    for (int up_moves = 0; up_moves <= config.steps; ++up_moves) {
        const int down_moves = config.steps - up_moves;
        const Real spot = market.spot * std::pow(up, up_moves) * std::pow(down, down_moves);
        node_values[static_cast<std::size_t>(up_moves)] = option.payoff(spot);
    }

    for (int step = config.steps - 1; step >= 0; --step) {
        for (int up_moves = 0; up_moves <= step; ++up_moves) {
            const auto index = static_cast<std::size_t>(up_moves);
            const Real continuation = discount
                * (probability_up * node_values[index + 1U]
                    + (1.0 - probability_up) * node_values[index]);

            if (option.exercise_type() == ExerciseType::American) {
                const int down_moves = step - up_moves;
                const Real spot = market.spot * std::pow(up, up_moves) * std::pow(down, down_moves);
                node_values[index] = std::max(continuation, option.payoff(spot));
            } else {
                node_values[index] = continuation;
            }
        }
    }

    return {node_values[0], config.steps, up, down, probability_up, discount};
}

} // namespace qre::pricing
