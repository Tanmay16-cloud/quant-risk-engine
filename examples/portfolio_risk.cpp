#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/risk/portfolio.hpp"

#include <iomanip>
#include <iostream>
#include <vector>

int main()
{
    try {
        const qre::BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};

        qre::risk::Portfolio portfolio;
        portfolio.add_position(qre::risk::PortfolioPosition(
            "long_atm_calls",
            qre::VanillaOption(qre::OptionType::Call, 100.0, 1.0),
            100.0));
        portfolio.add_position(qre::risk::PortfolioPosition(
            "short_otm_puts",
            qre::VanillaOption(qre::OptionType::Put, 90.0, 0.75),
            -40.0));

        const auto valuation = portfolio.value_and_greeks(market);
        const auto down_10 = qre::risk::ScenarioAnalyzer::evaluate(
            portfolio,
            market,
            qre::risk::MarketScenario {"spot_down_10", 0.90});
        const auto up_10 = qre::risk::ScenarioAnalyzer::evaluate(
            portfolio,
            market,
            qre::risk::MarketScenario {"spot_up_10", 1.10});

        const std::vector<qre::Real> historical_returns {
            -0.025,
            0.012,
            -0.041,
            0.018,
            -0.030,
            0.006,
            -0.052,
            0.021
        };
        const auto historical_var = qre::risk::ValueAtRiskCalculator::historical_from_returns(
            portfolio,
            market,
            historical_returns,
            0.95);
        const auto parametric_var = qre::risk::ValueAtRiskCalculator::parametric_delta_normal(
            portfolio,
            market,
            1.0 / 252.0,
            0.20,
            0.95);
        const auto monte_carlo_var = qre::risk::ValueAtRiskCalculator::monte_carlo_full_revaluation(
            portfolio,
            market,
            qre::risk::MonteCarloVaRConfig {20000, 42, 1.0 / 252.0, 0.20},
            0.95);

        std::cout << std::fixed << std::setprecision(8)
                  << "Portfolio value: " << valuation.value << '\n'
                  << "Delta: " << valuation.greeks.delta << '\n'
                  << "Gamma: " << valuation.greeks.gamma << '\n'
                  << "Vega: " << valuation.greeks.vega << '\n'
                  << "Theta: " << valuation.greeks.theta << '\n'
                  << "Rho: " << valuation.greeks.rho << '\n'
                  << "Scenario spot_down_10 P&L: " << down_10.pnl << '\n'
                  << "Scenario spot_up_10 P&L: " << up_10.pnl << '\n'
                  << "Historical 95% VaR: " << historical_var.value_at_risk << '\n'
                  << "Historical 95% expected shortfall: " << historical_var.expected_shortfall << '\n'
                  << "Parametric 95% VaR: " << parametric_var.value_at_risk << '\n'
                  << "Parametric 95% expected shortfall: " << parametric_var.expected_shortfall << '\n'
                  << "Monte Carlo 95% VaR: " << monte_carlo_var.value_at_risk << '\n'
                  << "Monte Carlo 95% expected shortfall: " << monte_carlo_var.expected_shortfall << '\n';
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << '\n';
        return 1;
    }

    return 0;
}

