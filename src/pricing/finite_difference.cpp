#include "qre/pricing/finite_difference.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace qre::pricing {

namespace {

void validate_config(const FiniteDifferenceConfig& config)
{
    if (config.spot_steps < 3) {
        throw DomainError("finite-difference spot_steps must be at least 3");
    }
    if (config.time_steps <= 0) {
        throw DomainError("finite-difference time_steps must be positive");
    }
    if (config.spot_max_multiplier <= 1.0) {
        throw DomainError("finite-difference spot_max_multiplier must be greater than 1");
    }
}

Real lower_boundary(const VanillaOption& option, const BlackScholesMarketData& market, Real tau)
{
    Real boundary = 0.0;
    if (option.type() == OptionType::Put) {
        boundary = option.strike() * std::exp(-market.risk_free_rate * tau);
    }

    if (option.exercise_type() == ExerciseType::American) {
        boundary = std::max(boundary, option.payoff(0.0));
    }

    return boundary;
}

Real upper_boundary(const VanillaOption& option, const BlackScholesMarketData& market, Real spot_max, Real tau)
{
    Real boundary = 0.0;
    if (option.type() == OptionType::Call) {
        boundary = spot_max * std::exp(-market.dividend_yield * tau)
            - option.strike() * std::exp(-market.risk_free_rate * tau);
    } else {
        boundary = option.strike() * std::exp(-market.risk_free_rate * tau)
            - spot_max * std::exp(-market.dividend_yield * tau);
    }

    boundary = std::max(boundary, 0.0);
    if (option.exercise_type() == ExerciseType::American) {
        boundary = std::max(boundary, option.payoff(spot_max));
    }

    return boundary;
}

Real interpolate_price(const std::vector<Real>& values, Real spot, Real spot_step_size)
{
    const auto last_index = static_cast<int>(values.size()) - 1;
    const Real spot_max = spot_step_size * static_cast<Real>(last_index);

    if (spot <= 0.0) {
        return values.front();
    }
    if (spot >= spot_max) {
        return values.back();
    }

    const Real position = spot / spot_step_size;
    const int lower_index = static_cast<int>(std::floor(position));
    const Real weight = position - static_cast<Real>(lower_index);
    return values[static_cast<std::size_t>(lower_index)] * (1.0 - weight)
        + values[static_cast<std::size_t>(lower_index + 1)] * weight;
}

std::vector<Real> solve_tridiagonal(
    std::vector<Real> lower,
    std::vector<Real> diagonal,
    std::vector<Real> upper,
    std::vector<Real> rhs)
{
    const auto n = static_cast<int>(diagonal.size());
    if (n == 0) {
        return {};
    }

    for (int i = 1; i < n; ++i) {
        if (std::abs(diagonal[static_cast<std::size_t>(i - 1)]) < 1.0e-14) {
            throw DomainError("tridiagonal solver encountered a near-zero pivot");
        }

        const Real factor = lower[static_cast<std::size_t>(i)] / diagonal[static_cast<std::size_t>(i - 1)];
        diagonal[static_cast<std::size_t>(i)] -= factor * upper[static_cast<std::size_t>(i - 1)];
        rhs[static_cast<std::size_t>(i)] -= factor * rhs[static_cast<std::size_t>(i - 1)];
    }

    if (std::abs(diagonal.back()) < 1.0e-14) {
        throw DomainError("tridiagonal solver encountered a near-zero pivot");
    }

    std::vector<Real> solution(static_cast<std::size_t>(n));
    solution.back() = rhs.back() / diagonal.back();

    for (int i = n - 2; i >= 0; --i) {
        solution[static_cast<std::size_t>(i)] = (rhs[static_cast<std::size_t>(i)]
            - upper[static_cast<std::size_t>(i)] * solution[static_cast<std::size_t>(i + 1)])
            / diagonal[static_cast<std::size_t>(i)];
    }

    return solution;
}

struct Coefficients {
    std::vector<Real> lower;
    std::vector<Real> center;
    std::vector<Real> upper;
};

Coefficients build_operator_coefficients(
    const BlackScholesMarketData& market,
    int spot_steps,
    Real spot_step_size)
{
    Coefficients coefficients;
    coefficients.lower.resize(static_cast<std::size_t>(spot_steps + 1));
    coefficients.center.resize(static_cast<std::size_t>(spot_steps + 1));
    coefficients.upper.resize(static_cast<std::size_t>(spot_steps + 1));

    const Real variance = market.volatility * market.volatility;
    const Real carry = market.risk_free_rate - market.dividend_yield;

    for (int i = 1; i < spot_steps; ++i) {
        const Real spot = spot_step_size * static_cast<Real>(i);
        const Real diffusion = 0.5 * variance * spot * spot / (spot_step_size * spot_step_size);
        const Real convection = 0.5 * carry * spot / spot_step_size;

        coefficients.lower[static_cast<std::size_t>(i)] = diffusion - convection;
        coefficients.center[static_cast<std::size_t>(i)] = -2.0 * diffusion - market.risk_free_rate;
        coefficients.upper[static_cast<std::size_t>(i)] = diffusion + convection;
    }

    return coefficients;
}

void apply_early_exercise(
    const VanillaOption& option,
    std::vector<Real>& values,
    Real spot_step_size)
{
    if (option.exercise_type() != ExerciseType::American) {
        return;
    }

    for (int i = 0; i < static_cast<int>(values.size()); ++i) {
        const Real spot = spot_step_size * static_cast<Real>(i);
        values[static_cast<std::size_t>(i)] = std::max(values[static_cast<std::size_t>(i)], option.payoff(spot));
    }
}

std::vector<Real> explicit_step(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const Coefficients& coefficients,
    const std::vector<Real>& current,
    Real spot_step_size,
    Real spot_max,
    Real dt,
    Real tau_next)
{
    const int spot_steps = static_cast<int>(current.size()) - 1;
    std::vector<Real> next(current.size());
    next.front() = lower_boundary(option, market, tau_next);
    next.back() = upper_boundary(option, market, spot_max, tau_next);

    for (int i = 1; i < spot_steps; ++i) {
        const auto index = static_cast<std::size_t>(i);
        next[index] = current[index] + dt
            * (coefficients.lower[index] * current[index - 1]
                + coefficients.center[index] * current[index]
                + coefficients.upper[index] * current[index + 1]);
    }

    apply_early_exercise(option, next, spot_step_size);
    return next;
}

std::vector<Real> theta_step(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const Coefficients& coefficients,
    const std::vector<Real>& current,
    Real spot_step_size,
    Real spot_max,
    Real dt,
    Real tau_old,
    Real tau_next,
    Real theta)
{
    const int spot_steps = static_cast<int>(current.size()) - 1;
    const int interior_count = spot_steps - 1;

    std::vector<Real> lower(static_cast<std::size_t>(interior_count));
    std::vector<Real> diagonal(static_cast<std::size_t>(interior_count));
    std::vector<Real> upper(static_cast<std::size_t>(interior_count));
    std::vector<Real> rhs(static_cast<std::size_t>(interior_count));

    for (int i = 1; i < spot_steps; ++i) {
        const auto grid_index = static_cast<std::size_t>(i);
        const auto matrix_index = static_cast<std::size_t>(i - 1);
        const Real a = coefficients.lower[grid_index];
        const Real b = coefficients.center[grid_index];
        const Real c = coefficients.upper[grid_index];

        lower[matrix_index] = -theta * dt * a;
        diagonal[matrix_index] = 1.0 - theta * dt * b;
        upper[matrix_index] = -theta * dt * c;

        rhs[matrix_index] = current[grid_index] + (1.0 - theta) * dt
            * (a * current[grid_index - 1] + b * current[grid_index] + c * current[grid_index + 1]);
    }

    const Real left_next = lower_boundary(option, market, tau_next);
    const Real right_next = upper_boundary(option, market, spot_max, tau_next);
    rhs.front() -= lower.front() * left_next;
    rhs.back() -= upper.back() * right_next;

    const auto interior = solve_tridiagonal(lower, diagonal, upper, rhs);

    std::vector<Real> next(current.size());
    next.front() = left_next;
    next.back() = right_next;
    for (int i = 1; i < spot_steps; ++i) {
        next[static_cast<std::size_t>(i)] = interior[static_cast<std::size_t>(i - 1)];
    }

    (void)tau_old;
    apply_early_exercise(option, next, spot_step_size);
    return next;
}

} // namespace

Real BlackScholesFiniteDifferencePricer::price(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const FiniteDifferenceConfig& config)
{
    return price_with_details(option, market, config).price;
}

FiniteDifferenceResult BlackScholesFiniteDifferencePricer::price_with_details(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const FiniteDifferenceConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        return {option.payoff(market.spot), config.spot_steps, config.time_steps, market.spot, 0.0, 0.0, config.scheme};
    }

    const Real spot_max = config.spot_max_multiplier * std::max(market.spot, option.strike());
    const Real spot_step_size = spot_max / static_cast<Real>(config.spot_steps);
    const Real time_step_size = expiry / static_cast<Real>(config.time_steps);
    const auto coefficients = build_operator_coefficients(market, config.spot_steps, spot_step_size);

    std::vector<Real> values(static_cast<std::size_t>(config.spot_steps + 1));
    for (int i = 0; i <= config.spot_steps; ++i) {
        const Real spot = spot_step_size * static_cast<Real>(i);
        values[static_cast<std::size_t>(i)] = option.payoff(spot);
    }

    for (int step = 0; step < config.time_steps; ++step) {
        const Real tau_old = time_step_size * static_cast<Real>(step);
        const Real tau_next = time_step_size * static_cast<Real>(step + 1);

        if (config.scheme == FiniteDifferenceScheme::Explicit) {
            values = explicit_step(
                option,
                market,
                coefficients,
                values,
                spot_step_size,
                spot_max,
                time_step_size,
                tau_next);
        } else {
            const Real theta = config.scheme == FiniteDifferenceScheme::Implicit ? 1.0 : 0.5;
            values = theta_step(
                option,
                market,
                coefficients,
                values,
                spot_step_size,
                spot_max,
                time_step_size,
                tau_old,
                tau_next,
                theta);
        }
    }

    return {
        interpolate_price(values, market.spot, spot_step_size),
        config.spot_steps,
        config.time_steps,
        spot_max,
        spot_step_size,
        time_step_size,
        config.scheme
    };
}

} // namespace qre::pricing
