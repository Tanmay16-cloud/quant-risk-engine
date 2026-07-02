#include "qre/market/volatility_surface.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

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

qre::Real parse_real(const char* value)
{
    return std::strtod(value, nullptr);
}

void print_usage()
{
    std::cout
        << "Usage:\n"
        << "  qre_vol_surface --strike 105 --expiry 0.75\n";
}

} // namespace

int main(int argc, char** argv)
{
    qre::Real strike = 105.0;
    qre::Real expiry = 0.75;

    try {
        for (int i = 1; i < argc; ++i) {
            const std::string key = argv[i];
            const auto require_value = [&]() -> const char* {
                if (i + 1 >= argc) {
                    throw qre::DomainError("missing value for " + key);
                }
                return argv[++i];
            };

            if (key == "--strike") {
                strike = parse_real(require_value());
            } else if (key == "--expiry") {
                expiry = parse_real(require_value());
            } else if (key == "--help" || key == "-h") {
                print_usage();
                return 0;
            } else {
                throw qre::DomainError("unknown argument: " + key);
            }
        }

        const auto surface = sample_surface();
        const auto query = surface.query(strike, expiry);
        const auto violations = surface.calendar_arbitrage_violations();

        std::cout << std::fixed << std::setprecision(8)
                  << "Strike: " << query.strike << '\n'
                  << "Expiry: " << query.expiry_years << '\n'
                  << "Volatility: " << query.volatility << '\n'
                  << "Total variance: " << query.total_variance << '\n'
                  << "Used strike extrapolation: " << std::boolalpha << query.used_strike_extrapolation << '\n'
                  << "Used expiry extrapolation: " << query.used_expiry_extrapolation << '\n'
                  << "Calendar arbitrage free: " << violations.empty() << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}

