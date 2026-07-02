#include "qre/pricing/monte_carlo.hpp"

#include "qre/pricing/black_scholes.hpp"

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
}

void validate_european_option(const VanillaOption& option)
{
    if (option.exercise_type() != ExerciseType::European) {
        throw DomainError("Monte Carlo vanilla pricer supports European exercise only");
    }
}

struct PathPayoffs {
    Real target {};
    Real control {};
};

struct SimulationSums {
    std::uint64_t observed_paths {};
    Real target_sum {};
    Real target_sum_squares {};
    Real control_sum {};
    Real control_sum_squares {};
    Real target_control_sum {};

    void record(PathPayoffs payoffs, Real discount_factor)
    {
        const Real discounted_target = discount_factor * payoffs.target;
        const Real discounted_control = discount_factor * payoffs.control;
        target_sum += discounted_target;
        target_sum_squares += discounted_target * discounted_target;
        control_sum += discounted_control;
        control_sum_squares += discounted_control * discounted_control;
        target_control_sum += discounted_target * discounted_control;
        ++observed_paths;
    }

    void merge(const SimulationSums& other)
    {
        observed_paths += other.observed_paths;
        target_sum += other.target_sum;
        target_sum_squares += other.target_sum_squares;
        control_sum += other.control_sum;
        control_sum_squares += other.control_sum_squares;
        target_control_sum += other.target_control_sum;
    }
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

template <typename PathPayoff>
MonteCarloResult simulate_discounted_payoffs(
    const MonteCarloConfig& config,
    Real discount_factor,
    Real control_expected_price,
    PathPayoff&& path_payoff)
{
    validate_config(config);

    const auto started_at = std::chrono::steady_clock::now();
    const unsigned int worker_count = resolve_worker_threads(config);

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
        std::vector<Real> shocks(static_cast<std::size_t>(config.time_steps));

        while (sums.observed_paths < assigned_paths) {
            for (Real& shock : shocks) {
                shock = normal(generator);
            }

            sums.record(path_payoff(shocks, 1.0), discount_factor);

            if (config.antithetic_variates && sums.observed_paths < assigned_paths) {
                sums.record(path_payoff(shocks, -1.0), discount_factor);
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
    const Real target_mean = totals.target_sum / count;
    const Real control_mean = totals.control_sum / count;
    const Real target_variance = totals.observed_paths > 1
        ? (totals.target_sum_squares - count * target_mean * target_mean) / (count - 1.0)
        : 0.0;
    const Real control_variance = totals.observed_paths > 1
        ? (totals.control_sum_squares - count * control_mean * control_mean) / (count - 1.0)
        : 0.0;
    const Real covariance = totals.observed_paths > 1
        ? (totals.target_control_sum - count * target_mean * control_mean) / (count - 1.0)
        : 0.0;

    const bool use_control = config.control_variate && control_variance > 0.0;
    const Real beta = use_control ? covariance / control_variance : 0.0;
    const Real adjusted_mean = use_control
        ? target_mean - beta * (control_mean - control_expected_price)
        : target_mean;
    const Real adjusted_variance = use_control
        ? target_variance + beta * beta * control_variance - 2.0 * beta * covariance
        : target_variance;

    const Real raw_standard_error = std::sqrt(std::max(target_variance, 0.0) / count);
    const Real standard_error = std::sqrt(std::max(adjusted_variance, 0.0) / count);
    const Real price = adjusted_mean;
    static constexpr Real normal_95 = 1.959963984540054;

    return {
        price,
        standard_error,
        price - normal_95 * standard_error,
        price + normal_95 * standard_error,
        raw_standard_error,
        beta,
        totals.observed_paths,
        config.time_steps,
        config.seed,
        config.antithetic_variates,
        use_control,
        worker_count,
        elapsed_seconds,
        elapsed_seconds > 0.0 ? count / elapsed_seconds : 0.0
    };
}

struct GbmStep {
    Real drift {};
    Real diffusion {};

    [[nodiscard]] Real next_spot(Real spot, Real shock, Real shock_multiplier) const
    {
        return spot * std::exp(drift + diffusion * shock_multiplier * shock);
    }
};

GbmStep gbm_step(const BlackScholesMarketData& market, Real expiry, int time_steps)
{
    const Real dt = expiry / static_cast<Real>(time_steps);
    return {
        (market.risk_free_rate - market.dividend_yield - 0.5 * market.volatility * market.volatility) * dt,
        market.volatility * std::sqrt(dt)
    };
}

} // namespace

MonteCarloResult MonteCarloPricer::price_european(
    const VanillaOption& option,
    const BlackScholesMarketData& market,
    const MonteCarloConfig& config)
{
    validate_european_option(option);
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        const Real payoff = option.payoff(market.spot);
        return {payoff, 0.0, payoff, payoff, 0.0, 0.0, config.paths, config.time_steps, config.seed, config.antithetic_variates, false, resolve_worker_threads(config), 0.0, 0.0};
    }

    const GbmStep step = gbm_step(market, expiry, config.time_steps);
    const Real discount = std::exp(-market.risk_free_rate * expiry);
    const Real control_price = BlackScholesPricer::price(option, market);

    return simulate_discounted_payoffs(config, discount, control_price, [&](const std::vector<Real>& shocks, Real shock_multiplier) {
        Real spot = market.spot;
        for (Real shock : shocks) {
            spot = step.next_spot(spot, shock, shock_multiplier);
        }
        const Real payoff = option.payoff(spot);
        return PathPayoffs {payoff, payoff};
    });
}

MonteCarloResult MonteCarloPricer::price_arithmetic_asian(
    const ArithmeticAsianOption& option,
    const BlackScholesMarketData& market,
    const MonteCarloConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        const Real payoff = option.payoff(market.spot);
        return {payoff, 0.0, payoff, payoff, 0.0, 0.0, config.paths, config.time_steps, config.seed, config.antithetic_variates, false, resolve_worker_threads(config), 0.0, 0.0};
    }

    const GbmStep step = gbm_step(market, expiry, config.time_steps);
    const Real discount = std::exp(-market.risk_free_rate * expiry);
    const VanillaOption control_option(option.type(), option.strike(), option.expiry_years());
    const Real control_price = BlackScholesPricer::price(control_option, market);

    return simulate_discounted_payoffs(config, discount, control_price, [&](const std::vector<Real>& shocks, Real shock_multiplier) {
        Real spot = market.spot;
        Real running_sum = 0.0;

        for (Real shock : shocks) {
            spot = step.next_spot(spot, shock, shock_multiplier);
            running_sum += spot;
        }

        const Real average_spot = running_sum / static_cast<Real>(shocks.size());
        return PathPayoffs {option.payoff(average_spot), control_option.payoff(spot)};
    });
}

MonteCarloResult MonteCarloPricer::price_barrier(
    const BarrierOption& option,
    const BlackScholesMarketData& market,
    const MonteCarloConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        const bool knocked_out = option.is_knocked_out(market.spot);
        const Real payoff = option.payoff(market.spot, knocked_out);
        return {payoff, 0.0, payoff, payoff, 0.0, 0.0, config.paths, config.time_steps, config.seed, config.antithetic_variates, false, resolve_worker_threads(config), 0.0, 0.0};
    }

    const GbmStep step = gbm_step(market, expiry, config.time_steps);
    const Real discount = std::exp(-market.risk_free_rate * expiry);
    const VanillaOption control_option(option.type(), option.strike(), option.expiry_years());
    const Real control_price = BlackScholesPricer::price(control_option, market);

    return simulate_discounted_payoffs(config, discount, control_price, [&](const std::vector<Real>& shocks, Real shock_multiplier) {
        Real spot = market.spot;
        bool knocked_out = option.is_knocked_out(spot);

        for (Real shock : shocks) {
            spot = step.next_spot(spot, shock, shock_multiplier);
            knocked_out = knocked_out || option.is_knocked_out(spot);
        }

        return PathPayoffs {option.payoff(spot, knocked_out), control_option.payoff(spot)};
    });
}

MonteCarloResult MonteCarloPricer::price_digital(
    const DigitalOption& option,
    const BlackScholesMarketData& market,
    const MonteCarloConfig& config)
{
    validate_config(config);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        const Real payoff = option.payoff(market.spot);
        return {payoff, 0.0, payoff, payoff, 0.0, 0.0, config.paths, config.time_steps, config.seed, config.antithetic_variates, false, resolve_worker_threads(config), 0.0, 0.0};
    }

    const GbmStep step = gbm_step(market, expiry, config.time_steps);
    const Real discount = std::exp(-market.risk_free_rate * expiry);
    const VanillaOption control_option(option.type(), option.strike(), option.expiry_years());
    const Real control_price = BlackScholesPricer::price(control_option, market);

    return simulate_discounted_payoffs(config, discount, control_price, [&](const std::vector<Real>& shocks, Real shock_multiplier) {
        Real spot = market.spot;
        for (Real shock : shocks) {
            spot = step.next_spot(spot, shock, shock_multiplier);
        }

        return PathPayoffs {option.payoff(spot), control_option.payoff(spot)};
    });
}

} // namespace qre::pricing
