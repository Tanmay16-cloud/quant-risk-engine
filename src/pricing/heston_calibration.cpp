#include "qre/pricing/heston_calibration.hpp"

#include "qre/instruments/vanilla_option.hpp"
#include "qre/pricing/heston_monte_carlo.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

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
        throw DomainError("Heston calibration objective does not support control variates");
    }
}

void validate_quote(const HestonCalibrationQuote& quote)
{
    if (!std::isfinite(quote.strike) || quote.strike <= 0.0) {
        throw DomainError("Heston calibration quote strike must be positive and finite");
    }
    if (!std::isfinite(quote.expiry_years) || quote.expiry_years <= 0.0) {
        throw DomainError("Heston calibration quote expiry must be positive and finite");
    }
    if (!std::isfinite(quote.market_price) || quote.market_price < 0.0) {
        throw DomainError("Heston calibration quote market price must be non-negative and finite");
    }
    if (!std::isfinite(quote.weight) || quote.weight <= 0.0) {
        throw DomainError("Heston calibration quote weight must be positive and finite");
    }
}

} // namespace

HestonCalibrationObjective::HestonCalibrationObjective(
    std::vector<HestonCalibrationQuote> quotes,
    MonteCarloConfig config)
    : quotes_(std::move(quotes))
    , config_(config)
{
    if (quotes_.empty()) {
        throw DomainError("Heston calibration objective requires at least one quote");
    }
    validate_config(config_);
    for (const auto& quote : quotes_) {
        validate_quote(quote);
    }
}

HestonCalibrationResult HestonCalibrationObjective::evaluate(const HestonMarketData& candidate) const
{
    candidate.validate();

    HestonCalibrationResult result;
    result.quote_errors.reserve(quotes_.size());

    Real squared_error_sum = 0.0;
    Real weight_sum = 0.0;

    for (const auto& quote : quotes_) {
        const VanillaOption option(quote.type, quote.strike, quote.expiry_years);
        const auto model = HestonMonteCarloPricer::price_european(option, candidate, config_);
        const Real error = model.price - quote.market_price;
        const Real weighted_squared_error = quote.weight * error * error;

        result.objective_value += weighted_squared_error;
        squared_error_sum += error * error;
        weight_sum += quote.weight;
        result.max_abs_error = std::max(result.max_abs_error, std::abs(error));
        result.quote_errors.push_back({
            quote,
            model.price,
            error,
            weighted_squared_error
        });
    }

    const Real quote_count = static_cast<Real>(quotes_.size());
    result.root_mean_squared_error = std::sqrt(squared_error_sum / quote_count);
    result.weighted_root_mean_squared_error = std::sqrt(result.objective_value / weight_sum);
    return result;
}

const std::vector<HestonCalibrationQuote>& HestonCalibrationObjective::quotes() const noexcept
{
    return quotes_;
}

const MonteCarloConfig& HestonCalibrationObjective::monte_carlo_config() const noexcept
{
    return config_;
}

} // namespace qre::pricing

