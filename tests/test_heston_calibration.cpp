#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/heston_calibration.hpp"
#include "qre/pricing/heston_monte_carlo.hpp"
#include "qre/pricing/monte_carlo.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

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

} // namespace

int main()
{
    using qre::HestonMarketData;
    using qre::OptionType;
    using qre::VanillaOption;
    using qre::pricing::HestonCalibrationObjective;
    using qre::pricing::HestonCalibrationQuote;
    using qre::pricing::HestonMonteCarloPricer;
    using qre::pricing::MonteCarloConfig;

    const HestonMarketData source_market {
        100.0,
        0.04,
        0.01,
        0.04,
        0.05,
        1.75,
        0.30,
        -0.55
    };
    const MonteCarloConfig config {12000, 48, 73, true, false, 1};
    const std::vector<HestonCalibrationQuote> quote_specs {
        {OptionType::Call, 90.0, 0.50, 0.0, 1.00},
        {OptionType::Call, 100.0, 1.00, 0.0, 1.50},
        {OptionType::Put, 110.0, 1.50, 0.0, 0.75}
    };

    std::vector<HestonCalibrationQuote> synthetic_quotes;
    synthetic_quotes.reserve(quote_specs.size());
    for (const auto& quote : quote_specs) {
        const VanillaOption option(quote.type, quote.strike, quote.expiry_years);
        const auto model = HestonMonteCarloPricer::price_european(option, source_market, config);
        synthetic_quotes.push_back({
            quote.type,
            quote.strike,
            quote.expiry_years,
            model.price,
            quote.weight
        });
    }

    const HestonCalibrationObjective objective(synthetic_quotes, config);
    const auto fitted = objective.evaluate(source_market);
    require_near("Calibration objective is zero at source parameters", fitted.objective_value, 0.0, 1.0e-12);
    require_near("Calibration RMSE is zero at source parameters", fitted.root_mean_squared_error, 0.0, 1.0e-12);
    require_near("Calibration weighted RMSE is zero at source parameters", fitted.weighted_root_mean_squared_error, 0.0, 1.0e-12);
    require_near("Calibration max absolute error is zero at source parameters", fitted.max_abs_error, 0.0, 1.0e-12);
    require_true("Calibration result preserves quote count", fitted.quote_errors.size() == synthetic_quotes.size());
    require_true("Calibration objective exposes quotes", objective.quotes().size() == synthetic_quotes.size());
    require_true("Calibration objective exposes Monte Carlo config", objective.monte_carlo_config().paths == config.paths);

    auto perturbed_market = source_market;
    perturbed_market.initial_variance = 0.09;
    perturbed_market.long_run_variance = 0.08;
    const auto perturbed = objective.evaluate(perturbed_market);
    require_true("Perturbed Heston parameters increase objective", perturbed.objective_value > 1.0e-4);
    require_true("Perturbed Heston parameters report non-zero RMSE", perturbed.root_mean_squared_error > 1.0e-3);
    require_true("Perturbed Heston parameters report max error", perturbed.max_abs_error > 1.0e-3);
    require_true("Quote error detail includes model prices", std::isfinite(perturbed.quote_errors.front().model_price));

    require_throws("Calibration objective rejects empty quotes", [&] {
        static_cast<void>(HestonCalibrationObjective({}, config));
    });

    require_throws("Calibration objective rejects non-positive strike", [&] {
        auto bad_quotes = synthetic_quotes;
        bad_quotes.front().strike = 0.0;
        static_cast<void>(HestonCalibrationObjective(bad_quotes, config));
    });

    require_throws("Calibration objective rejects non-positive expiry", [&] {
        auto bad_quotes = synthetic_quotes;
        bad_quotes.front().expiry_years = 0.0;
        static_cast<void>(HestonCalibrationObjective(bad_quotes, config));
    });

    require_throws("Calibration objective rejects negative market price", [&] {
        auto bad_quotes = synthetic_quotes;
        bad_quotes.front().market_price = -0.01;
        static_cast<void>(HestonCalibrationObjective(bad_quotes, config));
    });

    require_throws("Calibration objective rejects non-positive weight", [&] {
        auto bad_quotes = synthetic_quotes;
        bad_quotes.front().weight = 0.0;
        static_cast<void>(HestonCalibrationObjective(bad_quotes, config));
    });

    require_throws("Calibration objective rejects control variates", [&] {
        static_cast<void>(HestonCalibrationObjective(
            synthetic_quotes,
            MonteCarloConfig {1000, 16, 1, true, true, 1}));
    });

    require_throws("Calibration objective rejects invalid candidate market", [&] {
        auto bad_market = source_market;
        bad_market.correlation = -1.01;
        static_cast<void>(objective.evaluate(bad_market));
    });

    if (failures == 0) {
        std::cout << "[PASS] all Heston calibration tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

