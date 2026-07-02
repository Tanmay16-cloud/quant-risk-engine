#include "qre/instruments/path_dependent_options.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/math/normal.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/pricing/monte_carlo.hpp"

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

} // namespace

int main()
{
    using qre::ArithmeticAsianOption;
    using qre::BarrierOption;
    using qre::BarrierType;
    using qre::BlackScholesMarketData;
    using qre::DigitalOption;
    using qre::ExerciseType;
    using qre::OptionType;
    using qre::VanillaOption;
    using qre::pricing::BlackScholesPricer;
    using qre::pricing::MonteCarloConfig;
    using qre::pricing::MonteCarloPricer;
    using qre::math::standard_normal_cdf;

    const BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};
    const MonteCarloConfig config {120000, 64, 7, true};
    const MonteCarloConfig parallel_config {120000, 64, 7, true, false, 4};
    const VanillaOption call(OptionType::Call, 100.0, 1.0);
    const VanillaOption put(OptionType::Put, 100.0, 1.0);

    const auto call_mc = MonteCarloPricer::price_european(call, market, config);
    const auto call_bs = BlackScholesPricer::price(call, market);
    require_near("Monte Carlo European call matches Black-Scholes", call_mc.price, call_bs, 4.0 * call_mc.standard_error);
    require_true("Monte Carlo call has positive standard error", call_mc.standard_error > 0.0);
    require_true("Monte Carlo confidence interval contains price", call_mc.confidence_95_low <= call_mc.price && call_mc.price <= call_mc.confidence_95_high);

    const auto put_mc = MonteCarloPricer::price_european(put, market, config);
    const auto put_bs = BlackScholesPricer::price(put, market);
    require_near("Monte Carlo European put matches Black-Scholes", put_mc.price, put_bs, 4.0 * put_mc.standard_error);

    const auto parallel_call = MonteCarloPricer::price_european(call, market, parallel_config);
    require_true("Parallel Monte Carlo uses requested workers", parallel_call.worker_threads == 4);
    require_true("Parallel Monte Carlo reports throughput", parallel_call.paths_per_second > 0.0);
    require_near("Parallel Monte Carlo European call matches Black-Scholes", parallel_call.price, call_bs, 4.0 * parallel_call.standard_error);

    const auto controlled_call = MonteCarloPricer::price_european(call, market, MonteCarloConfig {20000, 64, 7, true, true, 1});
    require_true("European control variate is enabled", controlled_call.control_variate);
    require_near("European control variate recovers Black-Scholes", controlled_call.price, call_bs, 1.0e-10);
    require_true("European control variate removes almost all variance", controlled_call.standard_error < 1.0e-10);

    const ArithmeticAsianOption asian_call(OptionType::Call, 100.0, 1.0);
    const auto asian_mc = MonteCarloPricer::price_arithmetic_asian(asian_call, market, MonteCarloConfig {80000, 128, 11, true, false, 1});
    const auto asian_cv = MonteCarloPricer::price_arithmetic_asian(asian_call, market, MonteCarloConfig {80000, 128, 11, true, true, 1});
    require_true("Asian call price is positive", asian_mc.price > 0.0);
    require_true("Asian call is below matching European call for this scenario", asian_mc.price < call_bs);
    require_true("Asian control variate is enabled", asian_cv.control_variate);
    require_true("Asian control variate reduces standard error", asian_cv.standard_error < asian_mc.standard_error);
    require_true("Asian control variate reports raw standard error", asian_cv.raw_standard_error > asian_cv.standard_error);

    const DigitalOption digital_call(OptionType::Call, 100.0, 1.0, 10.0);
    const auto digital_mc = MonteCarloPricer::price_digital(digital_call, market, MonteCarloConfig {160000, 64, 19, true, false, 1});
    const auto digital_reference = digital_call.cash_payout()
        * std::exp(-market.risk_free_rate * digital_call.expiry_years())
        * standard_normal_cdf(BlackScholesPricer::d2(call, market));
    require_near("Digital call Monte Carlo matches cash-or-nothing formula", digital_mc.price, digital_reference, 4.0 * digital_mc.standard_error);
    require_true("Digital call has positive standard error", digital_mc.standard_error > 0.0);

    const DigitalOption digital_put(OptionType::Put, 100.0, 1.0, 10.0);
    const auto digital_put_mc = MonteCarloPricer::price_digital(digital_put, market, MonteCarloConfig {160000, 64, 23, true, false, 1});
    const auto digital_put_reference = digital_put.cash_payout()
        * std::exp(-market.risk_free_rate * digital_put.expiry_years())
        * standard_normal_cdf(-BlackScholesPricer::d2(put, market));
    require_near("Digital put Monte Carlo matches cash-or-nothing formula", digital_put_mc.price, digital_put_reference, 4.0 * digital_put_mc.standard_error);

    const BarrierOption high_up_and_out_call(OptionType::Call, 100.0, 1.0, 1000000.0, BarrierType::UpAndOut);
    const auto high_barrier = MonteCarloPricer::price_barrier(high_up_and_out_call, market, config);
    require_near("Very high up-and-out call approximates European call", high_barrier.price, call_bs, 4.0 * high_barrier.standard_error);

    const BarrierOption already_knocked_out_call(OptionType::Call, 100.0, 1.0, 90.0, BarrierType::UpAndOut);
    const auto knocked_out = MonteCarloPricer::price_barrier(already_knocked_out_call, market, MonteCarloConfig {1000, 8, 5, true});
    require_near("Already knocked-out up-and-out call is worthless", knocked_out.price, 0.0, 1.0e-12);
    require_near("Already knocked-out option has zero standard error", knocked_out.standard_error, 0.0, 1.0e-12);

    require_throws("Monte Carlo rejects zero paths", [&] {
        static_cast<void>(MonteCarloPricer::price_european(call, market, MonteCarloConfig {0, 64, 1, true, false, 1}));
    });

    require_throws("Monte Carlo rejects zero time steps", [&] {
        static_cast<void>(MonteCarloPricer::price_european(call, market, MonteCarloConfig {1000, 0, 1, true, false, 1}));
    });

    require_throws("Monte Carlo vanilla rejects American exercise", [&] {
        const VanillaOption american_call(OptionType::Call, 100.0, 1.0, ExerciseType::American);
        static_cast<void>(MonteCarloPricer::price_european(american_call, market, config));
    });

    if (failures == 0) {
        std::cout << "[PASS] all Monte Carlo tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}
