#include "qre/market/volatility_surface.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void require_near(const std::string& name, qre::Real actual, qre::Real expected, qre::Real tolerance)
{
    if (std::abs(actual - expected) > tolerance) {
        ++failures;
        std::cerr << "[FAIL] " << name << ": expected " << expected
                  << ", actual " << actual << ", tolerance " << tolerance << '\n';
    }
}

void require_true(const std::string& name, bool condition)
{
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << name << '\n';
    }
}

void require_throws(const std::string& name, const auto& callable)
{
    try {
        callable();
        ++failures;
        std::cerr << "[FAIL] " << name << ": expected exception\n";
    } catch (const std::exception&) {
    }
}

qre::VolatilitySurface sample_surface()
{
    return qre::VolatilitySurface::from_grid(
        {0.25, 0.50, 1.00, 2.00},
        {80.0, 100.0, 120.0},
        {
            {0.28, 0.22, 0.24},
            {0.26, 0.21, 0.23},
            {0.24, 0.20, 0.22},
            {0.23, 0.195, 0.215}
        });
}

} // namespace

int main()
{
    const auto surface = sample_surface();

    require_true("surface has four expiries", surface.expiries().size() == 4);
    require_true("surface has three strikes", surface.strikes().size() == 3);
    require_near("exact grid volatility", surface.volatility(100.0, 1.0), 0.20, 1.0e-12);

    const auto maturity_query = surface.query(100.0, 0.75);
    const qre::Real expected_total_variance = 0.5 * 0.21 * 0.21
        + (0.75 - 0.5) / (1.0 - 0.5) * (1.0 * 0.20 * 0.20 - 0.5 * 0.21 * 0.21);
    require_near("maturity interpolation uses total variance", maturity_query.total_variance, expected_total_variance, 1.0e-12);
    require_near("maturity interpolated volatility", maturity_query.volatility, std::sqrt(expected_total_variance / 0.75), 1.0e-12);

    const auto strike_query = surface.query(90.0, 1.0);
    const qre::Real expected_strike_total_variance = 0.5 * (1.0 * 0.24 * 0.24 + 1.0 * 0.20 * 0.20);
    require_near("strike interpolation uses total variance", strike_query.total_variance, expected_strike_total_variance, 1.0e-12);

    const auto extrapolated = surface.query(70.0, 3.0);
    require_true("query reports strike extrapolation", extrapolated.used_strike_extrapolation);
    require_true("query reports expiry extrapolation", extrapolated.used_expiry_extrapolation);
    require_true("extrapolated volatility stays positive", extrapolated.volatility > 0.0);

    const auto smile = surface.smile(0.75);
    require_true("smile has one point per strike", smile.size() == surface.strikes().size());
    require_near("smile preserves requested expiry", smile[1].expiry_years, 0.75, 1.0e-12);

    const auto term = surface.term_structure(105.0);
    require_true("term structure has one point per expiry", term.size() == surface.expiries().size());
    require_near("term structure preserves requested strike", term[0].strike, 105.0, 1.0e-12);

    require_true("sample surface is calendar-arbitrage free", surface.is_calendar_arbitrage_free());

    const auto bad_surface = qre::VolatilitySurface::from_grid(
        {1.0, 2.0},
        {100.0},
        {
            {0.30},
            {0.10}
        });
    const auto violations = bad_surface.calendar_arbitrage_violations();
    require_true("bad surface has calendar arbitrage violation", !violations.empty());
    require_near("violation strike is reported", violations.front().strike, 100.0, 1.0e-12);

    require_throws("surface rejects incomplete point grid", [] {
        static_cast<void>(qre::VolatilitySurface({
            {0.5, 100.0, 0.20},
            {1.0, 120.0, 0.22}
        }));
    });

    require_throws("surface rejects duplicate points", [] {
        static_cast<void>(qre::VolatilitySurface({
            {1.0, 100.0, 0.20},
            {1.0, 100.0, 0.21}
        }));
    });

    require_throws("surface rejects negative query strike", [&] {
        static_cast<void>(surface.volatility(-1.0, 1.0));
    });

    if (failures == 0) {
        std::cout << "[PASS] all volatility surface tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

