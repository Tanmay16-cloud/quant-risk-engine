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

struct HestonMarketData {
    Real spot {};
    Real risk_free_rate {};
    Real dividend_yield {};
    Real initial_variance {};
    Real long_run_variance {};
    Real mean_reversion_speed {};
    Real volatility_of_variance {};
    Real correlation {};

    void validate() const;
    [[nodiscard]] bool satisfies_feller_condition() const noexcept;
};

} // namespace qre
