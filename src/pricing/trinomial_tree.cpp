#include "qre/pricing/trinomial_tree.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace qre::pricing {

namespace {

void validate_config(const TrinomialTreeConfig& config)
{
    if (config.steps <= 0) {
        throw DomainError("trinomial tree steps must be positive");
    }
}

void validate_probability(Real probability, const char* name)
{
    static constexpr Real tolerance = 1.0e-12;
    if (probability < -tolerance || probability > 1.0 + tolerance || !std::isfinite(probability)) {
        throw DomainError(std::string(name) + " probability is outside [0, 1]");
    }
}

} // namespace

Real TrinomialTreePricer::price(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const TrinomialTreeConfig& config)
{
    return price_with_details(option, market, config).price;
}

TrinomialTreeResult TrinomialTreePricer::price_with_details(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const TrinomialTreeConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        return {option.payoff(market.spot), config.steps, 1.0, 1.0, 0.0, 1.0, 0.0, 1.0};
    }

    const Real dt = expiry / static_cast<Real>(config.steps);
    const Real up = std::exp(market.volatility * std::sqrt(2.0 * dt));
    const Real down = 1.0 / up;
    const Real discount = std::exp(-market.risk_free_rate * dt);

    const Real half_drift_growth = std::exp((market.risk_free_rate - market.dividend_yield) * dt / 2.0);
    const Real half_up = std::exp(market.volatility * std::sqrt(dt / 2.0));
    const Real half_down = 1.0 / half_up;
    const Real denominator = half_up - half_down;

    const Real probability_up = std::pow((half_drift_growth - half_down) / denominator, 2.0);
    const Real probability_down = std::pow((half_up - half_drift_growth) / denominator, 2.0);
    const Real probability_middle = 1.0 - probability_up - probability_down;

    validate_probability(probability_up, "trinomial up");
    validate_probability(probability_middle, "trinomial middle");
    validate_probability(probability_down, "trinomial down");

    const int offset = config.steps;
    const auto index = [offset](int net_moves) {
        return static_cast<std::size_t>(net_moves + offset);
    };

    std::vector<Real> next(static_cast<std::size_t>(2 * config.steps + 1));
    std::vector<Real> current(static_cast<std::size_t>(2 * config.steps + 1));

    const Real log_up = std::log(up);
    for (int net_moves = -config.steps; net_moves <= config.steps; ++net_moves) {
        const Real spot = market.spot * std::exp(log_up * static_cast<Real>(net_moves));
        next[index(net_moves)] = option.payoff(spot);
    }

    for (int step = config.steps - 1; step >= 0; --step) {
        for (int net_moves = -step; net_moves <= step; ++net_moves) {
            const Real continuation = discount
                * (probability_up * next[index(net_moves + 1)]
                    + probability_middle * next[index(net_moves)]
                    + probability_down * next[index(net_moves - 1)]);

            if (option.exercise_type() == ExerciseType::American) {
                const Real spot = market.spot * std::exp(log_up * static_cast<Real>(net_moves));
                current[index(net_moves)] = std::max(continuation, option.payoff(spot));
            } else {
                current[index(net_moves)] = continuation;
            }
        }

        next.swap(current);
    }

    return {
        next[index(0)],
        config.steps,
        up,
        down,
        probability_up,
        probability_middle,
        probability_down,
        discount
    };
}

} // namespace qre::pricing
