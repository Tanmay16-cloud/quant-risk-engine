#pragma once

#include "qre/core/types.hpp"
#include "qre/performance/batch_pricing.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace qre::performance {

struct LatencyStats {
    Real minimum {};
    Real mean {};
    Real p50 {};
    Real p95 {};
    Real p99 {};
    Real maximum {};
};

struct BenchmarkResult {
    std::string name;
    std::uint64_t iterations {};
    std::uint64_t batch_size {};
    std::uint64_t operations {};
    Real elapsed_seconds {};
    Real operations_per_second {};
    Real checksum {};
    LatencyStats latency;
};

class BenchmarkSuite {
public:
    [[nodiscard]] static LatencyStats summarize_latencies(std::vector<Real> samples);

    [[nodiscard]] static BenchmarkResult benchmark_batch_black_scholes(
        const VanillaBatchInput& input,
        std::uint64_t iterations,
        unsigned int worker_threads = 1);
};

} // namespace qre::performance

