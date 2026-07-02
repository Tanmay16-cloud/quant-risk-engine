#pragma once

#include "qre/core/types.hpp"
#include "qre/performance/thread_pool.hpp"
#include "qre/pricing/black_scholes.hpp"

#include <cstddef>
#include <vector>

namespace qre::performance {

struct VanillaBatchInput {
    std::vector<OptionType> option_types;
    std::vector<Real> spots;
    std::vector<Real> strikes;
    std::vector<Real> expiries;
    std::vector<Real> risk_free_rates;
    std::vector<Real> dividend_yields;
    std::vector<Real> volatilities;

    [[nodiscard]] std::size_t size() const noexcept;
    void validate() const;
};

struct BatchPricingResult {
    std::vector<Real> prices;
    std::vector<pricing::Greeks> greeks;
};

class BlackScholesBatchPricer {
public:
    [[nodiscard]] static std::vector<Real> price(const VanillaBatchInput& input);

    [[nodiscard]] static std::vector<Real> price_parallel(
        const VanillaBatchInput& input,
        unsigned int worker_threads = 0);

    [[nodiscard]] static std::vector<Real> price_parallel(
        const VanillaBatchInput& input,
        ThreadPool& thread_pool);

    [[nodiscard]] static BatchPricingResult price_and_greeks(const VanillaBatchInput& input);

    [[nodiscard]] static BatchPricingResult price_and_greeks_parallel(
        const VanillaBatchInput& input,
        unsigned int worker_threads = 0);

    [[nodiscard]] static BatchPricingResult price_and_greeks_parallel(
        const VanillaBatchInput& input,
        ThreadPool& thread_pool);
};

} // namespace qre::performance
