#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/finite_difference.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

struct Args {
    qre::OptionType type {qre::OptionType::Call};
    qre::ExerciseType exercise_type {qre::ExerciseType::European};
    qre::pricing::FiniteDifferenceScheme scheme {qre::pricing::FiniteDifferenceScheme::CrankNicolson};
    qre::Real spot {100.0};
    qre::Real strike {100.0};
    qre::Real risk_free_rate {0.05};
    qre::Real dividend_yield {0.0};
    qre::Real volatility {0.20};
    qre::Real expiry {1.0};
    int spot_steps {400};
    int time_steps {800};
    qre::Real spot_max_multiplier {4.0};
};

qre::Real parse_real(const char* value)
{
    return std::strtod(value, nullptr);
}

int parse_int(const char* value)
{
    return std::strtol(value, nullptr, 10);
}

std::string scheme_name(qre::pricing::FiniteDifferenceScheme scheme)
{
    if (scheme == qre::pricing::FiniteDifferenceScheme::Explicit) {
        return "explicit";
    }
    if (scheme == qre::pricing::FiniteDifferenceScheme::Implicit) {
        return "implicit";
    }
    return "crank-nicolson";
}

void print_usage()
{
    std::cout
        << "Usage:\n"
        << "  qre_pde --scheme crank-nicolson --type call --exercise european --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --spot-steps 400 --time-steps 800\n"
        << "  qre_pde --scheme implicit --type put --exercise american --spot 100 --strike 100 --rate 0.05 --vol 0.20 --expiry 1\n";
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

        if (key == "--scheme") {
            const std::string value = require_value();
            if (value == "explicit") {
                args.scheme = qre::pricing::FiniteDifferenceScheme::Explicit;
            } else if (value == "implicit") {
                args.scheme = qre::pricing::FiniteDifferenceScheme::Implicit;
            } else if (value == "crank-nicolson") {
                args.scheme = qre::pricing::FiniteDifferenceScheme::CrankNicolson;
            } else {
                throw qre::DomainError("--scheme must be explicit, implicit, or crank-nicolson");
            }
        } else if (key == "--type") {
            const std::string value = require_value();
            if (value == "call") {
                args.type = qre::OptionType::Call;
            } else if (value == "put") {
                args.type = qre::OptionType::Put;
            } else {
                throw qre::DomainError("--type must be call or put");
            }
        } else if (key == "--exercise") {
            const std::string value = require_value();
            if (value == "european") {
                args.exercise_type = qre::ExerciseType::European;
            } else if (value == "american") {
                args.exercise_type = qre::ExerciseType::American;
            } else {
                throw qre::DomainError("--exercise must be european or american");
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
        } else if (key == "--spot-steps") {
            args.spot_steps = parse_int(require_value());
        } else if (key == "--time-steps") {
            args.time_steps = parse_int(require_value());
        } else if (key == "--spot-max-multiplier") {
            args.spot_max_multiplier = parse_real(require_value());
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
        const qre::VanillaOption option(args.type, args.strike, args.expiry, args.exercise_type);
        const qre::BlackScholesMarketData market {
            args.spot,
            args.risk_free_rate,
            args.dividend_yield,
            args.volatility
        };
        const qre::pricing::FiniteDifferenceConfig config {
            args.spot_steps,
            args.time_steps,
            args.spot_max_multiplier,
            args.scheme
        };
        const auto result = qre::pricing::BlackScholesFiniteDifferencePricer::price_with_details(option, market, config);

        std::cout << std::fixed << std::setprecision(8)
                  << "Scheme: " << scheme_name(result.scheme) << '\n'
                  << "Price: " << result.price << '\n'
                  << "Spot steps: " << result.spot_steps << '\n'
                  << "Time steps: " << result.time_steps << '\n'
                  << "Spot max: " << result.spot_max << '\n'
                  << "Spot step size: " << result.spot_step_size << '\n'
                  << "Time step size: " << result.time_step_size << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}

