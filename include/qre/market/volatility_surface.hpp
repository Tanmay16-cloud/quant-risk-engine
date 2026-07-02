#pragma once

#include "qre/core/types.hpp"

#include <vector>

namespace qre {

struct VolatilityPoint {
    Real expiry_years {};
    Real strike {};
    Real volatility {};
};

struct VolatilitySurfaceQuery {
    Real volatility {};
    Real total_variance {};
    Real expiry_years {};
    Real strike {};
    bool used_expiry_extrapolation {};
    bool used_strike_extrapolation {};
};

struct CalendarArbitrageViolation {
    Real strike {};
    Real earlier_expiry {};
    Real later_expiry {};
    Real earlier_total_variance {};
    Real later_total_variance {};
};

class VolatilitySurface {
public:
    explicit VolatilitySurface(std::vector<VolatilityPoint> points);

    [[nodiscard]] static VolatilitySurface from_grid(
        std::vector<Real> expiries,
        std::vector<Real> strikes,
        std::vector<std::vector<Real>> volatilities);

    [[nodiscard]] VolatilitySurfaceQuery query(Real strike, Real expiry_years) const;
    [[nodiscard]] Real volatility(Real strike, Real expiry_years) const;

    [[nodiscard]] std::vector<VolatilityPoint> smile(Real expiry_years) const;
    [[nodiscard]] std::vector<VolatilityPoint> term_structure(Real strike) const;

    [[nodiscard]] bool is_calendar_arbitrage_free(Real tolerance = 1.0e-12) const;
    [[nodiscard]] std::vector<CalendarArbitrageViolation> calendar_arbitrage_violations(
        Real tolerance = 1.0e-12) const;

    [[nodiscard]] const std::vector<Real>& expiries() const noexcept;
    [[nodiscard]] const std::vector<Real>& strikes() const noexcept;

private:
    std::vector<Real> expiries_;
    std::vector<Real> strikes_;
    std::vector<std::vector<Real>> volatilities_;

    [[nodiscard]] Real total_variance_at_expiry_index(int expiry_index, Real strike) const;
};

} // namespace qre
