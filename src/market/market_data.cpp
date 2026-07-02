#include "qre/market/market_data.hpp"

#include <cmath>

namespace qre {

void BlackScholesMarketData::validate(bool require_positive_volatility) const
{
    if (!std::isfinite(spot) || spot <= 0.0) {
        throw DomainError("spot must be positive and finite");
    }
    if (!std::isfinite(risk_free_rate)) {
        throw DomainError("risk-free rate must be finite");
    }
    if (!std::isfinite(dividend_yield)) {
        throw DomainError("dividend yield must be finite");
    }
    if (!std::isfinite(volatility)) {
        throw DomainError("volatility must be finite");
    }
    if (require_positive_volatility && volatility <= 0.0) {
        throw DomainError("volatility must be positive");
    }
    if (!require_positive_volatility && volatility < 0.0) {
        throw DomainError("volatility must be non-negative");
    }
}

void HestonMarketData::validate() const
{
    if (!std::isfinite(spot) || spot <= 0.0) {
        throw DomainError("spot must be positive and finite");
    }
    if (!std::isfinite(risk_free_rate)) {
        throw DomainError("risk-free rate must be finite");
    }
    if (!std::isfinite(dividend_yield)) {
        throw DomainError("dividend yield must be finite");
    }
    if (!std::isfinite(initial_variance) || initial_variance < 0.0) {
        throw DomainError("Heston initial variance must be non-negative and finite");
    }
    if (!std::isfinite(long_run_variance) || long_run_variance < 0.0) {
        throw DomainError("Heston long-run variance must be non-negative and finite");
    }
    if (!std::isfinite(mean_reversion_speed) || mean_reversion_speed <= 0.0) {
        throw DomainError("Heston mean-reversion speed must be positive and finite");
    }
    if (!std::isfinite(volatility_of_variance) || volatility_of_variance < 0.0) {
        throw DomainError("Heston volatility of variance must be non-negative and finite");
    }
    if (!std::isfinite(correlation) || correlation < -1.0 || correlation > 1.0) {
        throw DomainError("Heston correlation must be between -1 and 1");
    }
}

bool HestonMarketData::satisfies_feller_condition() const noexcept
{
    return 2.0 * mean_reversion_speed * long_run_variance
        >= volatility_of_variance * volatility_of_variance;
}

} // namespace qre
