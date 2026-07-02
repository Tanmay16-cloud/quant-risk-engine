#include "qre/risk/portfolio.hpp"

#include "qre/math/normal.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <utility>

namespace qre::risk {

namespace {

void validate_finite(Real value, const char* name)
{
    if (!std::isfinite(value)) {
        throw DomainError(std::string(name) + " must be finite");
    }
}

void validate_positive_finite(Real value, const char* name)
{
    if (!std::isfinite(value) || value <= 0.0) {
        throw DomainError(std::string(name) + " must be positive and finite");
    }
}

void validate_confidence_level(Real confidence_level)
{
    if (!std::isfinite(confidence_level) || confidence_level <= 0.0 || confidence_level >= 1.0) {
        throw DomainError("confidence level must be between 0 and 1");
    }
}

pricing::Greeks scale_greeks(const pricing::Greeks& greeks, Real scale)
{
    return {
        greeks.delta * scale,
        greeks.gamma * scale,
        greeks.vega * scale,
        greeks.theta * scale,
        greeks.rho * scale
    };
}

void add_greeks(pricing::Greeks& total, const pricing::Greeks& contribution)
{
    total.delta += contribution.delta;
    total.gamma += contribution.gamma;
    total.vega += contribution.vega;
    total.theta += contribution.theta;
    total.rho += contribution.rho;
}

Real mean(const std::vector<Real>& values)
{
    return std::accumulate(values.begin(), values.end(), 0.0) / static_cast<Real>(values.size());
}

Real sample_standard_deviation(const std::vector<Real>& values, Real sample_mean)
{
    if (values.size() < 2U) {
        return 0.0;
    }

    Real squared_sum = 0.0;
    for (Real value : values) {
        const Real centered = value - sample_mean;
        squared_sum += centered * centered;
    }

    return std::sqrt(squared_sum / static_cast<Real>(values.size() - 1U));
}

Real normal_quantile(Real probability)
{
    validate_confidence_level(probability);

    Real low = -10.0;
    Real high = 10.0;
    for (int iteration = 0; iteration < 100; ++iteration) {
        const Real mid = 0.5 * (low + high);
        if (math::standard_normal_cdf(mid) < probability) {
            low = mid;
        } else {
            high = mid;
        }
    }

    return 0.5 * (low + high);
}

BlackScholesMarketData market_with_spot(const BlackScholesMarketData& base_market, Real spot)
{
    BlackScholesMarketData market = base_market;
    market.spot = spot;
    market.validate();
    return market;
}

std::vector<Real> revalued_pnl_from_spots(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    const std::vector<Real>& scenario_spots)
{
    const Real base_value = portfolio.value(base_market);
    std::vector<Real> pnl_samples;
    pnl_samples.reserve(scenario_spots.size());

    for (Real spot : scenario_spots) {
        const BlackScholesMarketData scenario_market = market_with_spot(base_market, spot);
        pnl_samples.push_back(portfolio.value(scenario_market) - base_value);
    }

    return pnl_samples;
}

} // namespace

PortfolioPosition::PortfolioPosition(std::string id, VanillaOption option, Real quantity)
    : id_(std::move(id))
    , option_(option)
    , quantity_(quantity)
{
    if (id_.empty()) {
        throw DomainError("portfolio position id must be non-empty");
    }
    validate_finite(quantity_, "portfolio position quantity");
    if (quantity_ == 0.0) {
        throw DomainError("portfolio position quantity must be non-zero");
    }
}

const std::string& PortfolioPosition::id() const noexcept
{
    return id_;
}

const VanillaOption& PortfolioPosition::option() const noexcept
{
    return option_;
}

Real PortfolioPosition::quantity() const noexcept
{
    return quantity_;
}

void Portfolio::add_position(PortfolioPosition position)
{
    positions_.push_back(std::move(position));
}

Real Portfolio::value(const BlackScholesMarketData& market) const
{
    return value_and_greeks(market).value;
}

pricing::Greeks Portfolio::aggregate_greeks(const BlackScholesMarketData& market) const
{
    return value_and_greeks(market).greeks;
}

PortfolioValuation Portfolio::value_and_greeks(const BlackScholesMarketData& market) const
{
    market.validate();

    PortfolioValuation valuation;
    valuation.positions.reserve(positions_.size());

    for (const auto& position : positions_) {
        const Real unit_price = pricing::BlackScholesPricer::price(position.option(), market);
        const pricing::Greeks unit_greeks = pricing::BlackScholesPricer::greeks(position.option(), market);
        const pricing::Greeks greek_contribution = scale_greeks(unit_greeks, position.quantity());
        const Real market_value = unit_price * position.quantity();

        valuation.value += market_value;
        add_greeks(valuation.greeks, greek_contribution);
        valuation.positions.push_back({
            position.id(),
            position.quantity(),
            unit_price,
            market_value,
            unit_greeks,
            greek_contribution
        });
    }

    return valuation;
}

bool Portfolio::empty() const noexcept
{
    return positions_.empty();
}

std::size_t Portfolio::size() const noexcept
{
    return positions_.size();
}

const std::vector<PortfolioPosition>& Portfolio::positions() const noexcept
{
    return positions_;
}

BlackScholesMarketData ScenarioAnalyzer::apply(
    const BlackScholesMarketData& base_market,
    const MarketScenario& scenario)
{
    base_market.validate();
    validate_positive_finite(scenario.spot_multiplier, "scenario spot multiplier");
    validate_finite(scenario.spot_shift, "scenario spot shift");
    validate_finite(scenario.rate_shift, "scenario rate shift");
    validate_finite(scenario.dividend_yield_shift, "scenario dividend yield shift");
    validate_positive_finite(scenario.volatility_multiplier, "scenario volatility multiplier");
    validate_finite(scenario.volatility_shift, "scenario volatility shift");

    BlackScholesMarketData scenario_market {
        base_market.spot * scenario.spot_multiplier + scenario.spot_shift,
        base_market.risk_free_rate + scenario.rate_shift,
        base_market.dividend_yield + scenario.dividend_yield_shift,
        base_market.volatility * scenario.volatility_multiplier + scenario.volatility_shift
    };
    scenario_market.validate();
    return scenario_market;
}

ScenarioResult ScenarioAnalyzer::evaluate(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    const MarketScenario& scenario)
{
    const Real base_value = portfolio.value(base_market);
    const BlackScholesMarketData scenario_market = apply(base_market, scenario);
    const auto scenario_valuation = portfolio.value_and_greeks(scenario_market);

    return {
        scenario,
        scenario_market,
        scenario_valuation.value,
        scenario_valuation.value - base_value,
        scenario_valuation.greeks
    };
}

std::vector<ScenarioResult> ScenarioAnalyzer::stress_test(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    const std::vector<MarketScenario>& scenarios)
{
    if (scenarios.empty()) {
        throw DomainError("stress test requires at least one scenario");
    }

    std::vector<ScenarioResult> results;
    results.reserve(scenarios.size());
    for (const auto& scenario : scenarios) {
        results.push_back(evaluate(portfolio, base_market, scenario));
    }

    return results;
}

ValueAtRiskResult ValueAtRiskCalculator::from_pnl_samples(
    std::vector<Real> pnl_samples,
    Real confidence_level)
{
    validate_confidence_level(confidence_level);
    if (pnl_samples.empty()) {
        throw DomainError("VaR requires at least one P&L sample");
    }
    for (Real pnl : pnl_samples) {
        validate_finite(pnl, "P&L sample");
    }

    const Real sample_mean = mean(pnl_samples);
    const Real sample_stddev = sample_standard_deviation(pnl_samples, sample_mean);

    std::vector<Real> losses;
    losses.reserve(pnl_samples.size());
    for (Real pnl : pnl_samples) {
        losses.push_back(-pnl);
    }

    std::sort(losses.begin(), losses.end());
    const auto index = static_cast<std::size_t>(
        std::ceil(confidence_level * static_cast<Real>(losses.size()))) - 1U;
    const std::size_t tail_index = std::min(index, losses.size() - 1U);
    const Real value_at_risk = losses[tail_index];

    Real tail_loss_sum = 0.0;
    for (std::size_t i = tail_index; i < losses.size(); ++i) {
        tail_loss_sum += losses[i];
    }
    const Real expected_shortfall = tail_loss_sum / static_cast<Real>(losses.size() - tail_index);

    return {
        confidence_level,
        value_at_risk,
        expected_shortfall,
        sample_mean,
        sample_stddev,
        pnl_samples.size()
    };
}

ValueAtRiskResult ValueAtRiskCalculator::historical_from_returns(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    const std::vector<Real>& spot_returns,
    Real confidence_level)
{
    if (spot_returns.empty()) {
        throw DomainError("historical VaR requires at least one return");
    }

    std::vector<Real> scenario_spots;
    scenario_spots.reserve(spot_returns.size());
    for (Real spot_return : spot_returns) {
        validate_finite(spot_return, "historical spot return");
        if (spot_return <= -1.0) {
            throw DomainError("historical spot return must be greater than -100%");
        }
        scenario_spots.push_back(base_market.spot * (1.0 + spot_return));
    }

    return from_pnl_samples(
        revalued_pnl_from_spots(portfolio, base_market, scenario_spots),
        confidence_level);
}

ValueAtRiskResult ValueAtRiskCalculator::parametric_delta_normal(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    Real horizon_years,
    Real annualized_spot_volatility,
    Real confidence_level)
{
    base_market.validate();
    validate_positive_finite(horizon_years, "VaR horizon");
    validate_positive_finite(annualized_spot_volatility, "annualized spot volatility");
    validate_confidence_level(confidence_level);

    const auto valuation = portfolio.value_and_greeks(base_market);
    const Real pnl_stddev = std::abs(valuation.greeks.delta * base_market.spot)
        * annualized_spot_volatility
        * std::sqrt(horizon_years);
    const Real z = normal_quantile(confidence_level);
    const Real value_at_risk = z * pnl_stddev;
    const Real expected_shortfall = pnl_stddev
        * math::standard_normal_pdf(z)
        / (1.0 - confidence_level);

    return {
        confidence_level,
        value_at_risk,
        expected_shortfall,
        0.0,
        pnl_stddev,
        0U
    };
}

ValueAtRiskResult ValueAtRiskCalculator::monte_carlo_full_revaluation(
    const Portfolio& portfolio,
    const BlackScholesMarketData& base_market,
    const MonteCarloVaRConfig& config,
    Real confidence_level)
{
    base_market.validate();
    validate_confidence_level(confidence_level);
    if (config.paths == 0) {
        throw DomainError("Monte Carlo VaR path count must be positive");
    }
    validate_positive_finite(config.horizon_years, "Monte Carlo VaR horizon");
    validate_positive_finite(config.annualized_spot_volatility, "Monte Carlo VaR volatility");

    std::mt19937_64 generator(config.seed);
    std::normal_distribution<Real> normal(0.0, 1.0);
    std::vector<Real> scenario_spots;
    scenario_spots.reserve(static_cast<std::size_t>(config.paths));

    const Real drift = (base_market.risk_free_rate
        - base_market.dividend_yield
        - 0.5 * config.annualized_spot_volatility * config.annualized_spot_volatility)
        * config.horizon_years;
    const Real diffusion = config.annualized_spot_volatility * std::sqrt(config.horizon_years);

    for (std::uint64_t path = 0; path < config.paths; ++path) {
        scenario_spots.push_back(base_market.spot * std::exp(drift + diffusion * normal(generator)));
    }

    return from_pnl_samples(
        revalued_pnl_from_spots(portfolio, base_market, scenario_spots),
        confidence_level);
}

} // namespace qre::risk

