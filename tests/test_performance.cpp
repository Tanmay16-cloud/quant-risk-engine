#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/performance/batch_pricing.hpp"
#include "qre/performance/benchmark.hpp"
#include "qre/performance/thread_pool.hpp"
#include "qre/pricing/black_scholes.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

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

qre::performance::VanillaBatchInput sample_batch()
{
    return {
        {qre::OptionType::Call, qre::OptionType::Put, qre::OptionType::Call, qre::OptionType::Put},
        {100.0, 105.0, 95.0, 110.0},
        {100.0, 100.0, 90.0, 120.0},
        {1.0, 0.5, 1.5, 2.0},
        {0.05, 0.04, 0.03, 0.02},
        {0.0, 0.01, 0.0, 0.02},
        {0.20, 0.25, 0.18, 0.30}
    };
}

} // namespace

int main()
{
    using qre::BlackScholesMarketData;
    using qre::VanillaOption;
    using qre::performance::BenchmarkSuite;
    using qre::performance::BlackScholesBatchPricer;
    using qre::performance::ThreadPool;
    using qre::pricing::BlackScholesPricer;

    const auto input = sample_batch();
    require_true("Batch input reports size", input.size() == 4U);

    const auto sequential_prices = BlackScholesBatchPricer::price(input);
    for (std::size_t index = 0; index < input.size(); ++index) {
        const VanillaOption option(input.option_types[index], input.strikes[index], input.expiries[index]);
        const BlackScholesMarketData market {
            input.spots[index],
            input.risk_free_rates[index],
            input.dividend_yields[index],
            input.volatilities[index]
        };
        require_near(
            "Sequential batch price matches scalar Black-Scholes",
            sequential_prices[index],
            BlackScholesPricer::price(option, market),
            1.0e-12);
    }

    const auto parallel_prices = BlackScholesBatchPricer::price_parallel(input, 2);
    for (std::size_t index = 0; index < input.size(); ++index) {
        require_near("Parallel batch price matches sequential", parallel_prices[index], sequential_prices[index], 1.0e-12);
    }

    ThreadPool pool(2);
    const auto pooled_prices = BlackScholesBatchPricer::price_parallel(input, pool);
    for (std::size_t index = 0; index < input.size(); ++index) {
        require_near("Pooled batch price matches sequential", pooled_prices[index], sequential_prices[index], 1.0e-12);
    }

    const auto sequential_full = BlackScholesBatchPricer::price_and_greeks(input);
    const auto parallel_full = BlackScholesBatchPricer::price_and_greeks_parallel(input, pool);
    for (std::size_t index = 0; index < input.size(); ++index) {
        require_near("Parallel batch Greeks price matches sequential", parallel_full.prices[index], sequential_full.prices[index], 1.0e-12);
        require_near("Parallel batch delta matches sequential", parallel_full.greeks[index].delta, sequential_full.greeks[index].delta, 1.0e-12);
        require_near("Parallel batch gamma matches sequential", parallel_full.greeks[index].gamma, sequential_full.greeks[index].gamma, 1.0e-12);
        require_near("Parallel batch vega matches sequential", parallel_full.greeks[index].vega, sequential_full.greeks[index].vega, 1.0e-12);
    }

    auto future = pool.submit([] {
        return 42;
    });
    require_true("Thread pool submit returns future result", future.get() == 42);

    std::vector<int> squares(8U);
    pool.parallel_for(0U, squares.size(), [&](std::size_t index) {
        squares[index] = static_cast<int>(index * index);
    });
    require_true("Thread pool parallel_for fills work range", squares[7] == 49);

    const auto latency = BenchmarkSuite::summarize_latencies({0.10, 0.20, 0.30, 0.40, 0.50});
    require_near("Latency minimum", latency.minimum, 0.10, 1.0e-12);
    require_near("Latency p50", latency.p50, 0.30, 1.0e-12);
    require_near("Latency p95 nearest rank", latency.p95, 0.50, 1.0e-12);
    require_near("Latency p99 nearest rank", latency.p99, 0.50, 1.0e-12);
    require_near("Latency maximum", latency.maximum, 0.50, 1.0e-12);

    const auto benchmark = BenchmarkSuite::benchmark_batch_black_scholes(input, 3, 1);
    require_true("Benchmark records iterations", benchmark.iterations == 3U);
    require_true("Benchmark records batch size", benchmark.batch_size == input.size());
    require_true("Benchmark records operations", benchmark.operations == 12U);
    require_true("Benchmark records throughput", benchmark.operations_per_second > 0.0);
    require_true("Benchmark records finite checksum", std::isfinite(benchmark.checksum));
    require_true("Benchmark records latency stats", benchmark.latency.p50 >= 0.0);

    require_throws("Batch input rejects mismatched vectors", [&] {
        auto bad_input = input;
        bad_input.volatilities.pop_back();
        static_cast<void>(BlackScholesBatchPricer::price(bad_input));
    });

    require_throws("Batch input rejects empty batches", [&] {
        static_cast<void>(BlackScholesBatchPricer::price({}));
    });

    require_throws("Thread pool parallel_for rejects invalid range", [&] {
        pool.parallel_for(3U, 2U, [](std::size_t) {});
    });

    require_throws("Latency summary rejects empty input", [&] {
        static_cast<void>(BenchmarkSuite::summarize_latencies({}));
    });

    require_throws("Benchmark rejects zero iterations", [&] {
        static_cast<void>(BenchmarkSuite::benchmark_batch_black_scholes(input, 0, 1));
    });

    if (failures == 0) {
        std::cout << "[PASS] all performance tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

