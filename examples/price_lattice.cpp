#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/binomial_tree.hpp"
#include "qre/pricing/trinomial_tree.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

struct Args {
    std::string model {"crr"};
    qre::OptionType type {qre::OptionType::Put};
    qre::ExerciseType exercise_type {qre::ExerciseType::American};
    qre::Real spot {100.0};
    qre::Real strike {100.0};
    qre::Real risk_free_rate {0.05};
    qre::Real dividend_yield {0.0};
    qre::Real volatility {0.20};
    qre::Real expiry {1.0};
    int steps {500};
};

qre::Real parse_real(const char* value)
{
    return std::strtod(value, nullptr);
}

int parse_int(const char* value)
{
    return std::strtol(value, nullptr, 10);
}

void print_usage()
{
    std::cout
        << "Usage:\n"
        << "  qre_lattice --model crr --type put --exercise american --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --steps 500\n"
        << "  qre_lattice --model trinomial --type put --exercise american --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --steps 500\n";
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

        if (key == "--model") {
            args.model = require_value();
            if (args.model != "crr" && args.model != "trinomial") {
                throw qre::DomainError("--model must be crr or trinomial");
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
        } else if (key == "--steps") {
            args.steps = parse_int(require_value());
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
        std::cout << std::fixed << std::setprecision(8)
                  << "Model: " << args.model << '\n';

        if (args.model == "trinomial") {
            const qre::pricing::TrinomialTreeConfig config {args.steps};
            const auto result = qre::pricing::TrinomialTreePricer::price_with_details(option, market, config);
            std::cout << "Price: " << result.price << '\n'
                      << "Steps: " << result.steps << '\n'
                      << "Up factor: " << result.up_factor << '\n'
                      << "Down factor: " << result.down_factor << '\n'
                      << "Risk-neutral up probability: " << result.risk_neutral_up_probability << '\n'
                      << "Risk-neutral middle probability: " << result.risk_neutral_middle_probability << '\n'
                      << "Risk-neutral down probability: " << result.risk_neutral_down_probability << '\n'
                      << "Discount factor per step: " << result.discount_factor_per_step << '\n';
        } else {
            const qre::pricing::BinomialTreeConfig config {args.steps};
            const auto result = qre::pricing::CrrBinomialTreePricer::price_with_details(option, market, config);
            std::cout << "Price: " << result.price << '\n'
                      << "Steps: " << result.steps << '\n'
                      << "Up factor: " << result.up_factor << '\n'
                      << "Down factor: " << result.down_factor << '\n'
                      << "Risk-neutral up probability: " << result.risk_neutral_up_probability << '\n'
                      << "Discount factor per step: " << result.discount_factor_per_step << '\n';
        }
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}
