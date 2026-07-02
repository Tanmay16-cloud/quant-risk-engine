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

} // namespace qre

