#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/heston_monte_carlo.hpp"
#include "qre/pricing/monte_carlo.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

struct Args {
    qre::OptionType type {qre::OptionType::Call};
    qre::Real spot {100.0};
    qre::Real strike {100.0};
    qre::Real risk_free_rate {0.05};
    qre::Real dividend_yield {0.0};
    qre::Real initial_variance {0.04};
    qre::Real long_run_variance {0.04};
    qre::Real mean_reversion_speed {2.0};
    qre::Real volatility_of_variance {0.30};
    qre::Real correlation {-0.50};
    qre::Real expiry {1.0};
    std::uint64_t paths {100000};
    int steps {252};
    std::uint64_t seed {42};
    bool antithetic {true};
    unsigned int threads {1};
};

qre::Real parse_real(const char* value)
{
    return std::strtod(value, nullptr);
}

std::uint64_t parse_uint64(const char* value)
{
    return std::strtoull(value, nullptr, 10);
}

int parse_int(const char* value)
{
    return std::strtol(value, nullptr, 10);
}

bool parse_bool(const std::string& value)
{
    if (value == "true" || value == "1" || value == "yes") {
        return true;
    }
    if (value == "false" || value == "0" || value == "no") {
        return false;
    }
    throw qre::DomainError("boolean value must be true/false, yes/no, or 1/0");
}

void print_usage()
{
    std::cout
        << "Usage:\n"
        << "  qre_heston --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --v0 0.04 --theta 0.04 --kappa 2 --xi 0.30 --rho -0.50 --expiry 1 --paths 100000 --steps 252\n";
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
        } else if (key == "--v0" || key == "--initial-variance") {
            args.initial_variance = parse_real(require_value());
        } else if (key == "--theta" || key == "--long-run-variance") {
            args.long_run_variance = parse_real(require_value());
        } else if (key == "--kappa" || key == "--mean-reversion") {
            args.mean_reversion_speed = parse_real(require_value());
        } else if (key == "--xi" || key == "--vol-of-var") {
            args.volatility_of_variance = parse_real(require_value());
        } else if (key == "--rho" || key == "--correlation") {
            args.correlation = parse_real(require_value());
        } else if (key == "--expiry") {
            args.expiry = parse_real(require_value());
        } else if (key == "--paths") {
            args.paths = parse_uint64(require_value());
        } else if (key == "--steps") {
            args.steps = parse_int(require_value());
        } else if (key == "--seed") {
            args.seed = parse_uint64(require_value());
        } else if (key == "--antithetic") {
            args.antithetic = parse_bool(require_value());
        } else if (key == "--threads") {
            const int parsed_threads = parse_int(require_value());
            if (parsed_threads < 0) {
                throw qre::DomainError("--threads must be non-negative");
            }
            args.threads = static_cast<unsigned int>(parsed_threads);
        } else if (key == "--help" || key == "-h") {
            print_usage();
            std::exit(0);
        } else {
            throw qre::DomainError("unknown argument: " + key);
        }
    }

    return args;
}

void print_result(
    const qre::HestonMarketData& market,
    const qre::pricing::MonteCarloResult& result)
{
    std::cout << std::fixed << std::setprecision(8)
              << "Model: heston\n"
              << "Price: " << result.price << '\n'
              << "Standard error: " << result.standard_error << '\n'
              << "95% confidence low: " << result.confidence_95_low << '\n'
              << "95% confidence high: " << result.confidence_95_high << '\n'
              << "Paths: " << result.paths << '\n'
              << "Time steps: " << result.time_steps << '\n'
              << "Seed: " << result.seed << '\n'
              << "Antithetic variates: " << std::boolalpha << result.antithetic_variates << '\n'
              << "Worker threads: " << std::noboolalpha << result.worker_threads << '\n'
              << "Elapsed seconds: " << result.elapsed_seconds << '\n'
              << "Paths/sec: " << result.paths_per_second << '\n'
              << "Feller condition satisfied: " << std::boolalpha << market.satisfies_feller_condition() << '\n';
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const Args args = parse_args(argc, argv);
        const qre::VanillaOption option(args.type, args.strike, args.expiry);
        const qre::HestonMarketData market {
            args.spot,
            args.risk_free_rate,
            args.dividend_yield,
            args.initial_variance,
            args.long_run_variance,
            args.mean_reversion_speed,
            args.volatility_of_variance,
            args.correlation
        };
        const qre::pricing::MonteCarloConfig config {
            args.paths,
            args.steps,
            args.seed,
            args.antithetic,
            false,
            args.threads
        };

        print_result(market, qre::pricing::HestonMonteCarloPricer::price_european(option, market, config));
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}

