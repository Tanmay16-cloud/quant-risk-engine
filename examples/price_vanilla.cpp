#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/pricing/implied_volatility.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>

namespace {

struct Args {
    qre::OptionType type {qre::OptionType::Call};
    qre::Real spot {100.0};
    qre::Real strike {100.0};
    qre::Real risk_free_rate {0.05};
    qre::Real dividend_yield {0.0};
    qre::Real volatility {0.20};
    qre::Real expiry {1.0};
    std::optional<qre::Real> implied_vol_target;
};

qre::Real parse_real(const char* value)
{
    return std::strtod(value, nullptr);
}

void print_usage()
{
    std::cout
        << "Usage:\n"
        << "  qre_price --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1\n"
        << "  qre_price --type call --spot 100 --strike 100 --rate 0.05 --expiry 1 --implied-vol 10.45058357\n";
}

Args parse_args(int argc, char** argv)
{
    Args args;

    for (int i = 1; i < argc; ++i) {
        const std::string key = argv[i];
        const auto require_value = [&]() -> const char* {
            if (i + 1 >= argc) {
                throw qre::DomainError("missing value for " + key);
            }
            return argv[++i];
        };

        if (key == "--type") {
            const std::string value = require_value();
            if (value == "call") {
                args.type = qre::OptionType::Call;
            } else if (value == "put") {
                args.type = qre::OptionType::Put;
            } else {
                throw qre::DomainError("--type must be call or put");
            }
        } else if (key == "--spot") {
            args.spot = parse_real(require_value());
        } else if (key == "--strike") {
            args.strike = parse_real(require_value());
        } else if (key == "--rate") {
            args.risk_free_rate = parse_real(require_value());
        } else if (key == "--dividend") {
            args.dividend_yield = parse_real(require_value());
        } else if (key == "--vol") {
            args.volatility = parse_real(require_value());
        } else if (key == "--expiry") {
            args.expiry = parse_real(require_value());
        } else if (key == "--implied-vol") {
            args.implied_vol_target = parse_real(require_value());
        } else if (key == "--help" || key == "-h") {
            print_usage();
            std::exit(0);
        } else {
            throw qre::DomainError("unknown argument: " + key);
        }
    }

    return args;
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const Args args = parse_args(argc, argv);
        const qre::VanillaOption option(args.type, args.strike, args.expiry);
        const qre::BlackScholesMarketData market {
            args.spot,
            args.risk_free_rate,
            args.dividend_yield,
            args.volatility
        };

        std::cout << std::fixed << std::setprecision(8);

        if (args.implied_vol_target.has_value()) {
            const auto iv = qre::pricing::ImpliedVolatilitySolver::solve(
                option,
                market,
                *args.implied_vol_target,
                args.volatility);

            std::cout << "Implied volatility: " << iv.volatility << '\n'
                      << "Converged: " << std::boolalpha << iv.converged << '\n'
                      << "Iterations: " << iv.iterations << '\n'
                      << "Price error: " << iv.price_error << '\n'
                      << "Method: " << iv.method << '\n';
            return iv.converged ? 0 : 2;
        }

        const auto result = qre::pricing::BlackScholesPricer::price_and_greeks(option, market);
        std::cout << "Price: " << result.price << '\n'
                  << "Delta: " << result.greeks.delta << '\n'
                  << "Gamma: " << result.greeks.gamma << '\n'
                  << "Vega: " << result.greeks.vega << '\n'
                  << "Theta: " << result.greeks.theta << '\n'
                  << "Rho: " << result.greeks.rho << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}

