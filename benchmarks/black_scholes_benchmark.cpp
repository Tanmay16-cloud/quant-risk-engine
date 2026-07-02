#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/performance/benchmark.hpp"

#include <cstdint>
#include <iomanip>
#include <iostream>

int main()
{
    qre::performance::VanillaBatchInput input;
    constexpr std::uint64_t batch_size = 2048;
    constexpr std::uint64_t iterations = 1000;

    input.option_types.reserve(batch_size);
    input.spots.reserve(batch_size);
    input.strikes.reserve(batch_size);
    input.expiries.reserve(batch_size);
    input.risk_free_rates.reserve(batch_size);
    input.dividend_yields.reserve(batch_size);
    input.volatilities.reserve(batch_size);

    for (std::uint64_t index = 0; index < batch_size; ++index) {
        input.option_types.push_back(index % 2U == 0U ? qre::OptionType::Call : qre::OptionType::Put);
        input.spots.push_back(95.0 + static_cast<qre::Real>(index % 11U));
        input.strikes.push_back(90.0 + static_cast<qre::Real>(index % 21U));
        input.expiries.push_back(0.25 + 0.25 * static_cast<qre::Real>(index % 8U));
        input.risk_free_rates.push_back(0.03 + 0.001 * static_cast<qre::Real>(index % 5U));
        input.dividend_yields.push_back(0.005 * static_cast<qre::Real>(index % 3U));
        input.volatilities.push_back(0.15 + 0.01 * static_cast<qre::Real>(index % 10U));
    }

    const auto sequential = qre::performance::BenchmarkSuite::benchmark_batch_black_scholes(
        input,
        iterations,
        1);
    const auto parallel = qre::performance::BenchmarkSuite::benchmark_batch_black_scholes(
        input,
        iterations,
        0);

    const auto print = [](const qre::performance::BenchmarkResult& result) {
        std::cout << "Benchmark: " << result.name << '\n'
                  << "Iterations: " << result.iterations << '\n'
                  << "Batch size: " << result.batch_size << '\n'
                  << "Operations: " << result.operations << '\n'
                  << "Elapsed seconds: " << result.elapsed_seconds << '\n'
                  << "Operations/sec: " << result.operations_per_second << '\n'
                  << "Latency p50 ms: " << result.latency.p50 * 1000.0 << '\n'
                  << "Latency p95 ms: " << result.latency.p95 * 1000.0 << '\n'
                  << "Latency p99 ms: " << result.latency.p99 * 1000.0 << '\n'
                  << "Checksum: " << result.checksum << "\n\n";
    };

    std::cout << std::fixed << std::setprecision(4);
    print(sequential);
    print(parallel);
}

