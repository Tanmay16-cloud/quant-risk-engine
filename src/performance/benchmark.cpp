#include "qre/performance/benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>

namespace qre::performance {

namespace {

void validate_latency_sample(Real sample)
{
    if (!std::isfinite(sample) || sample < 0.0) {
        throw DomainError("latency samples must be non-negative and finite");
    }
}

Real percentile_nearest_rank(const std::vector<Real>& sorted_samples, Real percentile)
{
    const auto rank = static_cast<std::size_t>(
        std::ceil(percentile * static_cast<Real>(sorted_samples.size()))) - 1U;
    return sorted_samples[std::min(rank, sorted_samples.size() - 1U)];
}

Real sum_prices(const std::vector<Real>& prices)
{
    return std::accumulate(prices.begin(), prices.end(), 0.0);
}

} // namespace

LatencyStats BenchmarkSuite::summarize_latencies(std::vector<Real> samples)
{
    if (samples.empty()) {
        throw DomainError("latency summary requires at least one sample");
    }

    for (Real sample : samples) {
        validate_latency_sample(sample);
    }

    std::sort(samples.begin(), samples.end());
    const Real sample_sum = std::accumulate(samples.begin(), samples.end(), 0.0);

    return {
        samples.front(),
        sample_sum / static_cast<Real>(samples.size()),
        percentile_nearest_rank(samples, 0.50),
        percentile_nearest_rank(samples, 0.95),
        percentile_nearest_rank(samples, 0.99),
        samples.back()
    };
}

BenchmarkResult BenchmarkSuite::benchmark_batch_black_scholes(
    const VanillaBatchInput& input,
    std::uint64_t iterations,
    unsigned int worker_threads)
{
    input.validate();
    if (iterations == 0U) {
        throw DomainError("benchmark iterations must be positive");
    }

    std::vector<Real> latency_samples;
    latency_samples.reserve(static_cast<std::size_t>(iterations));

    Real checksum = 0.0;
    const auto benchmark_started = std::chrono::steady_clock::now();

    if (worker_threads == 1U) {
        for (std::uint64_t iteration = 0; iteration < iterations; ++iteration) {
            const auto iteration_started = std::chrono::steady_clock::now();
            const auto prices = BlackScholesBatchPricer::price(input);
            const auto iteration_finished = std::chrono::steady_clock::now();

            checksum += sum_prices(prices);
            latency_samples.push_back(std::chrono::duration<Real>(iteration_finished - iteration_started).count());
        }
    } else {
        ThreadPool pool(worker_threads);
        for (std::uint64_t iteration = 0; iteration < iterations; ++iteration) {
            const auto iteration_started = std::chrono::steady_clock::now();
            const auto prices = BlackScholesBatchPricer::price_parallel(input, pool);
            const auto iteration_finished = std::chrono::steady_clock::now();

            checksum += sum_prices(prices);
            latency_samples.push_back(std::chrono::duration<Real>(iteration_finished - iteration_started).count());
        }
    }

    const auto benchmark_finished = std::chrono::steady_clock::now();
    const Real elapsed_seconds = std::chrono::duration<Real>(benchmark_finished - benchmark_started).count();
    const auto operations = iterations * static_cast<std::uint64_t>(input.size());

    return {
        worker_threads == 1U ? "black_scholes_batch" : "black_scholes_batch_parallel",
        iterations,
        static_cast<std::uint64_t>(input.size()),
        operations,
        elapsed_seconds,
        elapsed_seconds > 0.0 ? static_cast<Real>(operations) / elapsed_seconds : 0.0,
        checksum,
        summarize_latencies(std::move(latency_samples))
    };
}

} // namespace qre::performance
