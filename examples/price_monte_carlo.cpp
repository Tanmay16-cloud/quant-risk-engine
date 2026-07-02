#include "qre/instruments/path_dependent_options.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/monte_carlo.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

struct Args {
    std::string product {"european"};
    qre::OptionType type {qre::OptionType::Call};
    qre::BarrierType barrier_type {qre::BarrierType::UpAndOut};
    qre::Real spot {100.0};
    qre::Real strike {100.0};
    qre::Real risk_free_rate {0.05};
    qre::Real dividend_yield {0.0};
    qre::Real volatility {0.20};
    qre::Real expiry {1.0};
    qre::Real barrier {130.0};
    qre::Real payout {1.0};
    std::uint64_t paths {100000};
    int steps {252};
    std::uint64_t seed {42};
    bool antithetic {true};
    bool control_variate {false};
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
        << "  qre_monte_carlo --product european --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --paths 100000 --steps 252\n"
        << "  qre_monte_carlo --product asian --type call --spot 100 --strike 100 --rate 0.05 --vol 0.20 --expiry 1 --paths 100000 --steps 252 --control-variate true\n"
        << "  qre_monte_carlo --product digital --type call --payout 10 --spot 100 --strike 100 --rate 0.05 --vol 0.20 --expiry 1\n"
        << "  qre_monte_carlo --product barrier --barrier-type up-and-out --barrier 130 --type call --spot 100 --strike 100 --rate 0.05 --vol 0.20 --expiry 1 --threads 0\n";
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

        if (key == "--product") {
            args.product = require_value();
            if (args.product != "european" && args.product != "asian" && args.product != "barrier" && args.product != "digital") {
                throw qre::DomainError("--product must be european, asian, barrier, or digital");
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
        } else if (key == "--barrier-type") {
            const std::string value = require_value();
            if (value == "up-and-out") {
                args.barrier_type = qre::BarrierType::UpAndOut;
            } else if (value == "down-and-out") {
                args.barrier_type = qre::BarrierType::DownAndOut;
            } else {
                throw qre::DomainError("--barrier-type must be up-and-out or down-and-out");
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
        } else if (key == "--barrier") {
            args.barrier = parse_real(require_value());
        } else if (key == "--payout") {
            args.payout = parse_real(require_value());
        } else if (key == "--paths") {
            args.paths = parse_uint64(require_value());
        } else if (key == "--steps") {
            args.steps = parse_int(require_value());
        } else if (key == "--seed") {
            args.seed = parse_uint64(require_value());
        } else if (key == "--antithetic") {
            args.antithetic = parse_bool(require_value());
        } else if (key == "--control-variate") {
            args.control_variate = parse_bool(require_value());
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

void print_result(const std::string& product, const qre::pricing::MonteCarloResult& result)
{
    std::cout << std::fixed << std::setprecision(8)
              << "Product: " << product << '\n'
              << "Price: " << result.price << '\n'
              << "Standard error: " << result.standard_error << '\n'
              << "95% confidence low: " << result.confidence_95_low << '\n'
              << "95% confidence high: " << result.confidence_95_high << '\n'
              << "Paths: " << result.paths << '\n'
              << "Time steps: " << result.time_steps << '\n'
              << "Seed: " << result.seed << '\n'
              << "Antithetic variates: " << std::boolalpha << result.antithetic_variates << '\n'
              << "Control variate: " << result.control_variate << '\n'
              << "Control variate beta: " << std::noboolalpha << result.control_variate_beta << '\n'
              << "Raw standard error: " << result.raw_standard_error << '\n'
              << "Worker threads: " << result.worker_threads << '\n'
              << "Elapsed seconds: " << result.elapsed_seconds << '\n'
              << "Paths/sec: " << result.paths_per_second << '\n';
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const Args args = parse_args(argc, argv);
        const qre::BlackScholesMarketData market {
            args.spot,
            args.risk_free_rate,
            args.dividend_yield,
            args.volatility
        };
        const qre::pricing::MonteCarloConfig config {
            args.paths,
            args.steps,
            args.seed,
            args.antithetic,
            args.control_variate,
            args.threads
        };

        if (args.product == "asian") {
            const qre::ArithmeticAsianOption option(args.type, args.strike, args.expiry);
            print_result(args.product, qre::pricing::MonteCarloPricer::price_arithmetic_asian(option, market, config));
        } else if (args.product == "barrier") {
            const qre::BarrierOption option(args.type, args.strike, args.expiry, args.barrier, args.barrier_type);
            print_result(args.product, qre::pricing::MonteCarloPricer::price_barrier(option, market, config));
        } else if (args.product == "digital") {
            const qre::DigitalOption option(args.type, args.strike, args.expiry, args.payout);
            print_result(args.product, qre::pricing::MonteCarloPricer::price_digital(option, market, config));
        } else {
            const qre::VanillaOption option(args.type, args.strike, args.expiry);
            print_result(args.product, qre::pricing::MonteCarloPricer::price_european(option, market, config));
        }
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        print_usage();
        return 1;
    }

    return 0;
}
