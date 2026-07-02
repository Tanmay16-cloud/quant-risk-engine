#include "qre/pricing/heston_monte_carlo.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <thread>
#include <vector>

namespace qre::pricing {

namespace {

void validate_config(const MonteCarloConfig& config)
{
    if (config.paths == 0) {
        throw DomainError("Monte Carlo path count must be positive");
    }
    if (config.time_steps <= 0) {
        throw DomainError("Monte Carlo time steps must be positive");
    }
    if (config.control_variate) {
        throw DomainError("Heston Monte Carlo currently does not support control variates");
    }
}

void validate_european_option(const VanillaOption& option)
{
    if (option.exercise_type() != ExerciseType::European) {
        throw DomainError("Heston Monte Carlo pricer supports European exercise only");
    }
}

struct SimulationSums {
    std::uint64_t observed_paths {};
    Real payoff_sum {};
    Real payoff_sum_squares {};

    void record(Real discounted_payoff)
    {
        payoff_sum += discounted_payoff;
        payoff_sum_squares += discounted_payoff * discounted_payoff;
        ++observed_paths;
    }

    void merge(const SimulationSums& other)
    {
        observed_paths += other.observed_paths;
        payoff_sum += other.payoff_sum;
        payoff_sum_squares += other.payoff_sum_squares;
    }
};

struct ShockPair {
    Real variance {};
    Real independent {};
};

unsigned int resolve_worker_threads(const MonteCarloConfig& config)
{
    const unsigned int hardware_threads = std::max(1U, std::thread::hardware_concurrency());
    const unsigned int requested_threads = config.worker_threads == 0 ? hardware_threads : config.worker_threads;
    const auto capped_by_paths = static_cast<unsigned int>(
        std::min<std::uint64_t>(config.paths, static_cast<std::uint64_t>(requested_threads)));
    return std::max(1U, capped_by_paths);
}

std::uint64_t worker_seed(std::uint64_t seed, unsigned int worker_index)
{
    static constexpr std::uint64_t golden_ratio_stride = 0x9E3779B97F4A7C15ULL;
    return seed + golden_ratio_stride * static_cast<std::uint64_t>(worker_index);
}

Real next_spot(
    Real spot,
    Real positive_variance,
    Real risk_free_rate,
    Real dividend_yield,
    Real dt,
    Real spot_shock)
{
    return spot * std::exp(
        (risk_free_rate - dividend_yield - 0.5 * positive_variance) * dt
        + std::sqrt(positive_variance * dt) * spot_shock);
}

Real next_variance(
    Real variance,
    Real positive_variance,
    const HestonMarketData& market,
    Real dt,
    Real variance_shock)
{
    return variance
        + market.mean_reversion_speed * (market.long_run_variance - positive_variance) * dt
        + market.volatility_of_variance * std::sqrt(positive_variance * dt) * variance_shock;
}

Real path_payoff(
    const VanillaOption& option,
    const HestonMarketData& market,
    const std::vector<ShockPair>& shocks,
    Real shock_multiplier,
    Real dt,
    Real orthogonal_weight)
{
    Real spot = market.spot;
    Real variance = market.initial_variance;

    for (const ShockPair& shock : shocks) {
        const Real variance_shock = shock_multiplier * shock.variance;
        const Real spot_shock = market.correlation * variance_shock
            + orthogonal_weight * shock_multiplier * shock.independent;
        const Real positive_variance = std::max(variance, 0.0);

        spot = next_spot(
            spot,
            positive_variance,
            market.risk_free_rate,
            market.dividend_yield,
            dt,
            spot_shock);
        variance = next_variance(variance, positive_variance, market, dt, variance_shock);
    }

    return option.payoff(spot);
}

} // namespace

MonteCarloResult HestonMonteCarloPricer::price_european(
    const VanillaOption& option,
    const HestonMarketData& market,
    const MonteCarloConfig& config)
{
    validate_european_option(option);
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    const unsigned int worker_count = resolve_worker_threads(config);
    if (expiry == 0.0) {
        const Real payoff = option.payoff(market.spot);
        return {
            payoff,
            0.0,
            payoff,
            payoff,
            0.0,
            0.0,
            config.paths,
            config.time_steps,
            config.seed,
            config.antithetic_variates,
            false,
            worker_count,
            0.0,
            0.0
        };
    }

    const auto started_at = std::chrono::steady_clock::now();
    const Real dt = expiry / static_cast<Real>(config.time_steps);
    const Real discount = std::exp(-market.risk_free_rate * expiry);
    const Real orthogonal_weight = std::sqrt(std::max(1.0 - market.correlation * market.correlation, 0.0));

    const std::uint64_t base_paths = config.paths / worker_count;
    const std::uint64_t remainder_paths = config.paths % worker_count;

    std::vector<SimulationSums> worker_sums(worker_count);
    std::vector<std::thread> workers;
    workers.reserve(worker_count > 0 ? worker_count - 1U : 0U);

    const auto run_worker = [&](unsigned int worker_index) {
        const std::uint64_t assigned_paths = base_paths + (worker_index < remainder_paths ? 1U : 0U);
        auto& sums = worker_sums[worker_index];
        std::mt19937_64 generator(worker_seed(config.seed, worker_index));
        std::normal_distribution<Real> normal(0.0, 1.0);
        std::vector<ShockPair> shocks(static_cast<std::size_t>(config.time_steps));

        while (sums.observed_paths < assigned_paths) {
            for (ShockPair& shock : shocks) {
                shock.variance = normal(generator);
                shock.independent = normal(generator);
            }

            sums.record(discount * path_payoff(option, market, shocks, 1.0, dt, orthogonal_weight));

            if (config.antithetic_variates && sums.observed_paths < assigned_paths) {
                sums.record(discount * path_payoff(option, market, shocks, -1.0, dt, orthogonal_weight));
            }
        }
    };

    for (unsigned int worker_index = 1; worker_index < worker_count; ++worker_index) {
        workers.emplace_back(run_worker, worker_index);
    }

    run_worker(0);

    for (auto& worker : workers) {
        worker.join();
    }

    SimulationSums totals;
    for (const auto& sums : worker_sums) {
        totals.merge(sums);
    }

    const auto finished_at = std::chrono::steady_clock::now();
    const Real elapsed_seconds = std::chrono::duration<Real>(finished_at - started_at).count();
    const Real count = static_cast<Real>(totals.observed_paths);
    const Real price = totals.payoff_sum / count;
    const Real variance = totals.observed_paths > 1
        ? (totals.payoff_sum_squares - count * price * price) / (count - 1.0)
        : 0.0;
    const Real standard_error = std::sqrt(std::max(variance, 0.0) / count);
    static constexpr Real normal_95 = 1.959963984540054;

    return {
        price,
        standard_error,
        price - normal_95 * standard_error,
        price + normal_95 * standard_error,
        standard_error,
        0.0,
        totals.observed_paths,
        config.time_steps,
        config.seed,
        config.antithetic_variates,
        false,
        worker_count,
        elapsed_seconds,
        elapsed_seconds > 0.0 ? count / elapsed_seconds : 0.0
    };
}

} // namespace qre::pricing

