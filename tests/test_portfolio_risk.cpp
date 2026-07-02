#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"
#include "qre/risk/portfolio.hpp"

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
    using qre::BlackScholesMarketData;
    using qre::OptionType;
    using qre::Real;
    using qre::VanillaOption;
    using qre::pricing::BlackScholesPricer;
    using qre::risk::MarketScenario;
    using qre::risk::MonteCarloVaRConfig;
    using qre::risk::Portfolio;
    using qre::risk::PortfolioPosition;
    using qre::risk::ScenarioAnalyzer;
    using qre::risk::ValueAtRiskCalculator;

    const BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};
    const VanillaOption call(OptionType::Call, 100.0, 1.0);
    const VanillaOption put(OptionType::Put, 95.0, 1.0);

    Portfolio portfolio;
    portfolio.add_position(PortfolioPosition("calls", call, 10.0));
    portfolio.add_position(PortfolioPosition("puts", put, -4.0));

    const auto valuation = portfolio.value_and_greeks(market);
    const Real expected_value = 10.0 * BlackScholesPricer::price(call, market)
        - 4.0 * BlackScholesPricer::price(put, market);
    const auto call_greeks = BlackScholesPricer::greeks(call, market);
    const auto put_greeks = BlackScholesPricer::greeks(put, market);

    require_true("Portfolio size tracks positions", portfolio.size() == 2U);
    require_true("Portfolio is not empty", !portfolio.empty());
    require_near("Portfolio value aggregates position values", valuation.value, expected_value, 1.0e-10);
    require_near("Portfolio aggregate delta", valuation.greeks.delta, 10.0 * call_greeks.delta - 4.0 * put_greeks.delta, 1.0e-10);
    require_near("Portfolio aggregate gamma", valuation.greeks.gamma, 10.0 * call_greeks.gamma - 4.0 * put_greeks.gamma, 1.0e-10);
    require_near("Portfolio aggregate vega", valuation.greeks.vega, 10.0 * call_greeks.vega - 4.0 * put_greeks.vega, 1.0e-10);
    require_true("Position valuation includes details", valuation.positions.size() == 2U);

    const auto up_market = ScenarioAnalyzer::apply(market, MarketScenario {"spot_up", 1.10});
    require_near("Scenario spot multiplier applies", up_market.spot, 110.0, 1.0e-12);
    const auto up_result = ScenarioAnalyzer::evaluate(portfolio, market, MarketScenario {"spot_up", 1.10});
    require_near("Scenario P&L is revalued minus base", up_result.pnl, up_result.value - valuation.value, 1.0e-10);
    require_true("Spot-up scenario benefits positive-delta book", up_result.pnl > 0.0);

    const auto stress_results = ScenarioAnalyzer::stress_test(
        portfolio,
        market,
        {
            MarketScenario {"spot_down_10", 0.90},
            MarketScenario {"vol_up", 1.0, 0.0, 0.0, 0.0, 1.25}
        });
    require_true("Stress test returns one result per scenario", stress_results.size() == 2U);

    const auto sample_var = ValueAtRiskCalculator::from_pnl_samples(
        {10.0, -5.0, -20.0, 3.0, -2.0},
        0.80);
    require_near("P&L sample VaR uses loss quantile", sample_var.value_at_risk, 5.0, 1.0e-12);
    require_near("P&L sample expected shortfall averages tail losses", sample_var.expected_shortfall, 12.5, 1.0e-12);
    require_true("P&L sample observations are reported", sample_var.observations == 5U);

    const auto historical_var = ValueAtRiskCalculator::historical_from_returns(
        portfolio,
        market,
        {-0.05, -0.02, 0.01, 0.03, -0.08, 0.02},
        0.80);
    require_true("Historical VaR is positive for adverse spot history", historical_var.value_at_risk > 0.0);
    require_true("Historical expected shortfall is at least VaR", historical_var.expected_shortfall >= historical_var.value_at_risk);
    require_true("Historical VaR preserves observation count", historical_var.observations == 6U);

    const auto parametric_var = ValueAtRiskCalculator::parametric_delta_normal(
        portfolio,
        market,
        1.0 / 252.0,
        0.20,
        0.95);
    require_true("Parametric VaR is positive", parametric_var.value_at_risk > 0.0);
    require_true("Parametric expected shortfall exceeds VaR", parametric_var.expected_shortfall > parametric_var.value_at_risk);
    require_true("Parametric VaR reports analytic standard deviation", parametric_var.pnl_standard_deviation > 0.0);

    const auto mc_var = ValueAtRiskCalculator::monte_carlo_full_revaluation(
        portfolio,
        market,
        MonteCarloVaRConfig {3000, 11, 1.0 / 252.0, 0.20},
        0.95);
    require_true("Monte Carlo VaR is positive", mc_var.value_at_risk > 0.0);
    require_true("Monte Carlo expected shortfall exceeds VaR", mc_var.expected_shortfall >= mc_var.value_at_risk);
    require_true("Monte Carlo VaR reports path count", mc_var.observations == 3000U);

    require_throws("Portfolio rejects empty position id", [&] {
        static_cast<void>(PortfolioPosition("", call, 1.0));
    });

    require_throws("Portfolio rejects zero quantity", [&] {
        static_cast<void>(PortfolioPosition("zero", call, 0.0));
    });

    require_throws("Scenario rejects invalid spot multiplier", [&] {
        static_cast<void>(ScenarioAnalyzer::apply(market, MarketScenario {"bad", 0.0}));
    });

    require_throws("Stress test rejects empty scenario set", [&] {
        static_cast<void>(ScenarioAnalyzer::stress_test(portfolio, market, {}));
    });

    require_throws("VaR rejects invalid confidence", [&] {
        static_cast<void>(ValueAtRiskCalculator::from_pnl_samples({1.0, -1.0}, 1.0));
    });

    require_throws("Historical VaR rejects total-loss return", [&] {
        static_cast<void>(ValueAtRiskCalculator::historical_from_returns(portfolio, market, {-1.0}, 0.95));
    });

    require_throws("Parametric VaR rejects non-positive horizon", [&] {
        static_cast<void>(ValueAtRiskCalculator::parametric_delta_normal(portfolio, market, 0.0, 0.20, 0.95));
    });

    require_throws("Monte Carlo VaR rejects zero paths", [&] {
        static_cast<void>(ValueAtRiskCalculator::monte_carlo_full_revaluation(
            portfolio,
            market,
            MonteCarloVaRConfig {0, 11, 1.0 / 252.0, 0.20},
            0.95));
    });

    if (failures == 0) {
        std::cout << "[PASS] all portfolio risk tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}

