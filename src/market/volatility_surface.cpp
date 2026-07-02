#include "qre/market/volatility_surface.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace qre {

namespace {

void validate_positive_finite(Real value, const char* name)
{
    if (!std::isfinite(value) || value <= 0.0) {
        throw DomainError(std::string(name) + " must be positive and finite");
    }
}

std::vector<Real> sorted_unique(std::vector<Real> values)
{
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    return values;
}

int exact_index(const std::vector<Real>& values, Real value)
{
    const auto it = std::find(values.begin(), values.end(), value);
    if (it == values.end()) {
        throw DomainError("value is not present in volatility surface axis");
    }
    return static_cast<int>(std::distance(values.begin(), it));
}

int lower_bracket_index(const std::vector<Real>& values, Real value)
{
    if (value <= values.front()) {
        return 0;
    }
    if (value >= values.back()) {
        return static_cast<int>(values.size()) - 1;
    }

    const auto upper = std::upper_bound(values.begin(), values.end(), value);
    return static_cast<int>(std::distance(values.begin(), upper)) - 1;
}

Real linear_interpolate(Real x0, Real y0, Real x1, Real y1, Real x)
{
    if (x1 == x0) {
        return y0;
    }

    const Real weight = (x - x0) / (x1 - x0);
    return y0 * (1.0 - weight) + y1 * weight;
}

void validate_axes(const std::vector<Real>& expiries, const std::vector<Real>& strikes)
{
    if (expiries.empty()) {
        throw DomainError("volatility surface requires at least one expiry");
    }
    if (strikes.empty()) {
        throw DomainError("volatility surface requires at least one strike");
    }

    for (Real expiry : expiries) {
        validate_positive_finite(expiry, "expiry");
    }
    for (Real strike : strikes) {
        validate_positive_finite(strike, "strike");
    }

    if (!std::is_sorted(expiries.begin(), expiries.end()) || std::adjacent_find(expiries.begin(), expiries.end()) != expiries.end()) {
        throw DomainError("volatility surface expiries must be strictly increasing");
    }
    if (!std::is_sorted(strikes.begin(), strikes.end()) || std::adjacent_find(strikes.begin(), strikes.end()) != strikes.end()) {
        throw DomainError("volatility surface strikes must be strictly increasing");
    }
}

} // namespace

VolatilitySurface::VolatilitySurface(std::vector<VolatilityPoint> points)
{
    if (points.empty()) {
        throw DomainError("volatility surface requires at least one point");
    }

    std::vector<Real> expiries;
    std::vector<Real> strikes;
    expiries.reserve(points.size());
    strikes.reserve(points.size());

    for (const auto& point : points) {
        validate_positive_finite(point.expiry_years, "expiry");
        validate_positive_finite(point.strike, "strike");
        validate_positive_finite(point.volatility, "volatility");
        expiries.push_back(point.expiry_years);
        strikes.push_back(point.strike);
    }

    expiries_ = sorted_unique(expiries);
    strikes_ = sorted_unique(strikes);
    validate_axes(expiries_, strikes_);

    const auto missing = std::numeric_limits<Real>::quiet_NaN();
    volatilities_.assign(expiries_.size(), std::vector<Real>(strikes_.size(), missing));

    for (const auto& point : points) {
        const int expiry_index = exact_index(expiries_, point.expiry_years);
        const int strike_index = exact_index(strikes_, point.strike);
        auto& volatility = volatilities_[static_cast<std::size_t>(expiry_index)][static_cast<std::size_t>(strike_index)];

        if (!std::isnan(volatility)) {
            throw DomainError("duplicate volatility surface point");
        }
        volatility = point.volatility;
    }

    for (const auto& row : volatilities_) {
        for (Real volatility : row) {
            if (!std::isfinite(volatility) || volatility <= 0.0) {
                throw DomainError("volatility surface grid must be complete and positive");
            }
        }
    }
}

VolatilitySurface VolatilitySurface::from_grid(
    std::vector<Real> expiries,
    std::vector<Real> strikes,
    std::vector<std::vector<Real>> volatilities)
{
    validate_axes(expiries, strikes);
    if (volatilities.size() != expiries.size()) {
        throw DomainError("volatility grid row count must match expiry count");
    }

    std::vector<VolatilityPoint> points;
    points.reserve(expiries.size() * strikes.size());

    for (std::size_t expiry_index = 0; expiry_index < expiries.size(); ++expiry_index) {
        if (volatilities[expiry_index].size() != strikes.size()) {
            throw DomainError("volatility grid column count must match strike count");
        }

        for (std::size_t strike_index = 0; strike_index < strikes.size(); ++strike_index) {
            validate_positive_finite(volatilities[expiry_index][strike_index], "volatility");
            points.push_back({
                expiries[expiry_index],
                strikes[strike_index],
                volatilities[expiry_index][strike_index]
            });
        }
    }

    return VolatilitySurface(points);
}

VolatilitySurfaceQuery VolatilitySurface::query(Real strike, Real expiry_years) const
{
    validate_positive_finite(strike, "query strike");
    validate_positive_finite(expiry_years, "query expiry");

    const bool used_expiry_extrapolation = expiry_years < expiries_.front() || expiry_years > expiries_.back();
    const bool used_strike_extrapolation = strike < strikes_.front() || strike > strikes_.back();

    Real total_variance = 0.0;

    if (expiry_years <= expiries_.front()) {
        const Real first_total_variance = total_variance_at_expiry_index(0, strike);
        total_variance = first_total_variance * expiry_years / expiries_.front();
    } else if (expiry_years >= expiries_.back()) {
        const int last_index = static_cast<int>(expiries_.size()) - 1;
        const Real last_total_variance = total_variance_at_expiry_index(last_index, strike);
        const Real last_volatility = std::sqrt(last_total_variance / expiries_.back());
        total_variance = last_volatility * last_volatility * expiry_years;
    } else {
        const int lower_index = lower_bracket_index(expiries_, expiry_years);
        const int upper_index = lower_index + 1;
        const Real lower_total_variance = total_variance_at_expiry_index(lower_index, strike);
        const Real upper_total_variance = total_variance_at_expiry_index(upper_index, strike);

        total_variance = linear_interpolate(
            expiries_[static_cast<std::size_t>(lower_index)],
            lower_total_variance,
            expiries_[static_cast<std::size_t>(upper_index)],
            upper_total_variance,
            expiry_years);
    }

    total_variance = std::max(total_variance, 0.0);
    return {
        std::sqrt(total_variance / expiry_years),
        total_variance,
        expiry_years,
        strike,
        used_expiry_extrapolation,
        used_strike_extrapolation
    };
}

Real VolatilitySurface::volatility(Real strike, Real expiry_years) const
{
    return query(strike, expiry_years).volatility;
}

std::vector<VolatilityPoint> VolatilitySurface::smile(Real expiry_years) const
{
    validate_positive_finite(expiry_years, "smile expiry");

    std::vector<VolatilityPoint> output;
    output.reserve(strikes_.size());
    for (Real strike : strikes_) {
        output.push_back({expiry_years, strike, volatility(strike, expiry_years)});
    }
    return output;
}

std::vector<VolatilityPoint> VolatilitySurface::term_structure(Real strike) const
{
    validate_positive_finite(strike, "term structure strike");

    std::vector<VolatilityPoint> output;
    output.reserve(expiries_.size());
    for (Real expiry : expiries_) {
        output.push_back({expiry, strike, volatility(strike, expiry)});
    }
    return output;
}

bool VolatilitySurface::is_calendar_arbitrage_free(Real tolerance) const
{
    return calendar_arbitrage_violations(tolerance).empty();
}

std::vector<CalendarArbitrageViolation> VolatilitySurface::calendar_arbitrage_violations(
    Real tolerance) const
{
    if (tolerance < 0.0) {
        throw DomainError("calendar arbitrage tolerance must be non-negative");
    }

    std::vector<CalendarArbitrageViolation> violations;

    for (std::size_t strike_index = 0; strike_index < strikes_.size(); ++strike_index) {
        for (std::size_t expiry_index = 1; expiry_index < expiries_.size(); ++expiry_index) {
            const Real previous_expiry = expiries_[expiry_index - 1U];
            const Real current_expiry = expiries_[expiry_index];
            const Real previous_volatility = volatilities_[expiry_index - 1U][strike_index];
            const Real current_volatility = volatilities_[expiry_index][strike_index];
            const Real previous_total_variance = previous_volatility * previous_volatility * previous_expiry;
            const Real current_total_variance = current_volatility * current_volatility * current_expiry;

            if (current_total_variance + tolerance < previous_total_variance) {
                violations.push_back({
                    strikes_[strike_index],
                    previous_expiry,
                    current_expiry,
                    previous_total_variance,
                    current_total_variance
                });
            }
        }
    }

    return violations;
}

const std::vector<Real>& VolatilitySurface::expiries() const noexcept
{
    return expiries_;
}

const std::vector<Real>& VolatilitySurface::strikes() const noexcept
{
    return strikes_;
}

Real VolatilitySurface::total_variance_at_expiry_index(int expiry_index, Real strike) const
{
    const auto expiry_vector_index = static_cast<std::size_t>(expiry_index);
    const Real expiry = expiries_[expiry_vector_index];
    const auto& volatilities = volatilities_[expiry_vector_index];

    if (strike <= strikes_.front()) {
        const Real volatility = volatilities.front();
        return volatility * volatility * expiry;
    }
    if (strike >= strikes_.back()) {
        const Real volatility = volatilities.back();
        return volatility * volatility * expiry;
    }

    const int lower_index = lower_bracket_index(strikes_, strike);
    const int upper_index = lower_index + 1;

    const Real lower_volatility = volatilities[static_cast<std::size_t>(lower_index)];
    const Real upper_volatility = volatilities[static_cast<std::size_t>(upper_index)];
    const Real lower_total_variance = lower_volatility * lower_volatility * expiry;
    const Real upper_total_variance = upper_volatility * upper_volatility * expiry;

    return linear_interpolate(
        strikes_[static_cast<std::size_t>(lower_index)],
        lower_total_variance,
        strikes_[static_cast<std::size_t>(upper_index)],
        upper_total_variance,
        strike);
}

} // namespace qre
