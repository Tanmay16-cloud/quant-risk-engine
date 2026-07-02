#pragma once

#include "qre/core/types.hpp"
#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace qre::risk {

class PortfolioPosition {
public:
    PortfolioPosition(std::string id, VanillaOption option, Real quantity);

    [[nodiscard]] const std::string& id() const noexcept;
    [[nodiscard]] const VanillaOption& option() const noexcept;
    [[nodiscard]] Real quantity() const noexcept;

private:
    std::string id_;
    VanillaOption option_;
    Real quantity_;
};

struct PositionValuation {
    std::string id;
    Real quantity {};
    Real unit_price {};
    Real market_value {};
    pricing::Greeks unit_greeks {};
    pricing::Greeks greek_contribution {};
};

struct PortfolioValuation {
    Real value {};
    pricing::Greeks greeks {};
    std::vector<PositionValuation> positions;
};

class Portfolio {
public:
    void add_position(PortfolioPosition position);

    [[nodiscard]] Real value(const BlackScholesMarketData& market) const;
    [[nodiscard]] pricing::Greeks aggregate_greeks(const BlackScholesMarketData& market) const;
    [[nodiscard]] PortfolioValuation value_and_greeks(const BlackScholesMarketData& market) const;

    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] const std::vector<PortfolioPosition>& positions() const noexcept;

private:
    std::vector<PortfolioPosition> positions_;
};

struct MarketScenario {
    std::string name {"base"};
    Real spot_multiplier {1.0};
    Real spot_shift {};
    Real rate_shift {};
    Real dividend_yield_shift {};
    Real volatility_multiplier {1.0};
    Real volatility_shift {};
};

struct ScenarioResult {
    MarketScenario scenario;
    BlackScholesMarketData market;
    Real value {};
    Real pnl {};
    pricing::Greeks greeks {};
};

class ScenarioAnalyzer {
public:
    [[nodiscard]] static BlackScholesMarketData apply(
        const BlackScholesMarketData& base_market,
        const MarketScenario& scenario);

    [[nodiscard]] static ScenarioResult evaluate(
        const Portfolio& portfolio,
        const BlackScholesMarketData& base_market,
        const MarketScenario& scenario);

    [[nodiscard]] static std::vector<ScenarioResult> stress_test(
        const Portfolio& portfolio,
        const BlackScholesMarketData& base_market,
        const std::vector<MarketScenario>& scenarios);
};

struct ValueAtRiskResult {
    Real confidence_level {};
    Real value_at_risk {};
    Real expected_shortfall {};
    Real mean_pnl {};
    Real pnl_standard_deviation {};
    std::size_t observations {};
};

struct MonteCarloVaRConfig {
    std::uint64_t paths {100000};
    std::uint64_t seed {42};
    Real horizon_years {1.0 / 252.0};
    Real annualized_spot_volatility {0.20};
};

class ValueAtRiskCalculator {
public:
    [[nodiscard]] static ValueAtRiskResult from_pnl_samples(
        std::vector<Real> pnl_samples,
        Real confidence_level);

    [[nodiscard]] static ValueAtRiskResult historical_from_returns(
        const Portfolio& portfolio,
        const BlackScholesMarketData& base_market,
        const std::vector<Real>& spot_returns,
        Real confidence_level);

    [[nodiscard]] static ValueAtRiskResult parametric_delta_normal(
        const Portfolio& portfolio,
        const BlackScholesMarketData& base_market,
        Real horizon_years,
        Real annualized_spot_volatility,
        Real confidence_level);

    [[nodiscard]] static ValueAtRiskResult monte_carlo_full_revaluation(
        const Portfolio& portfolio,
        const BlackScholesMarketData& base_market,
        const MonteCarloVaRConfig& config,
        Real confidence_level);
};

} // namespace qre::risk

