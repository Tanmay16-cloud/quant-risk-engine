#pragma once

#include "qre/core/types.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/monte_carlo.hpp"

#include <vector>

namespace qre::pricing {

struct HestonCalibrationQuote {
    OptionType type {OptionType::Call};
    Real strike {};
    Real expiry_years {};
    Real market_price {};
    Real weight {1.0};
};

struct HestonCalibrationQuoteError {
    HestonCalibrationQuote quote {};
    Real model_price {};
    Real price_error {};
    Real weighted_squared_error {};
};

struct HestonCalibrationResult {
    Real objective_value {};
    Real root_mean_squared_error {};
    Real weighted_root_mean_squared_error {};
    Real max_abs_error {};
    std::vector<HestonCalibrationQuoteError> quote_errors;
};

class HestonCalibrationObjective {
public:
    explicit HestonCalibrationObjective(
        std::vector<HestonCalibrationQuote> quotes,
        MonteCarloConfig config = {});

    [[nodiscard]] HestonCalibrationResult evaluate(const HestonMarketData& candidate) const;
    [[nodiscard]] const std::vector<HestonCalibrationQuote>& quotes() const noexcept;
    [[nodiscard]] const MonteCarloConfig& monte_carlo_config() const noexcept;

private:
    std::vector<HestonCalibrationQuote> quotes_;
    MonteCarloConfig config_;
};

} // namespace qre::pricing

