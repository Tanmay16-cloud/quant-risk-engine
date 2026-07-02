#pragma once

#include "qre/core/types.hpp"

namespace qre {

struct BlackScholesMarketData {
    Real spot {};
    Real risk_free_rate {};
    Real dividend_yield {};
    Real volatility {};

    void validate(bool require_positive_volatility = true) const;
};

} // namespace qre

