#include "qre/pricing/black_scholes.hpp"

#include "qre/math/normal.hpp"

#include <cmath>

namespace qre::pricing {

namespace {

Real discounted_spot(const BlackScholesMarketData& market, Real expiry)
{
    return market.spot * std::exp(-market.dividend_yield * expiry);
}

Real discounted_strike(const VanillaOption& option, const BlackScholesMarketData& market)
{
    return option.strike() * std::exp(-market.risk_free_rate * option.expiry_years());
}

} // namespace

void BlackScholesPricer::validate_european_option(const VanillaOption& option)
{
    if (option.exercise_type() != ExerciseType::European) {
        throw DomainError("Black-Scholes analytical pricer supports European options only");
    }
}

Real BlackScholesPricer::d1(const VanillaOption& option, const BlackScholesMarketData& market)
{
    validate_european_option(option);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry <= 0.0) {
        throw DomainError("d1 is undefined at expiry");
    }

    const Real vol_sqrt_t = market.volatility * std::sqrt(expiry);
    return (std::log(market.spot / option.strike())
        + (market.risk_free_rate - market.dividend_yield + 0.5 * market.volatility * market.volatility) * expiry)
        / vol_sqrt_t;
}

Real BlackScholesPricer::d2(const VanillaOption& option, const BlackScholesMarketData& market)
{
    return d1(option, market) - market.volatility * std::sqrt(option.expiry_years());
}

Real BlackScholesPricer::price(const VanillaOption& option, const BlackScholesMarketData& market)
{
    validate_european_option(option);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        return option.payoff(market.spot);
    }

    const Real d_1 = d1(option, market);
    const Real d_2 = d_1 - market.volatility * std::sqrt(expiry);
    const Real spot_df = discounted_spot(market, expiry);
    const Real strike_df = discounted_strike(option, market);

    if (option.type() == OptionType::Call) {
        return spot_df * math::standard_normal_cdf(d_1)
            - strike_df * math::standard_normal_cdf(d_2);
    }

    return strike_df * math::standard_normal_cdf(-d_2)
        - spot_df * math::standard_normal_cdf(-d_1);
}

Greeks BlackScholesPricer::greeks(const VanillaOption& option, const BlackScholesMarketData& market)
{
    validate_european_option(option);
    market.validate();

    const Real expiry = option.expiry_years();
    if (expiry == 0.0) {
        return {};
    }

    const Real sqrt_t = std::sqrt(expiry);
    const Real d_1 = d1(option, market);
    const Real d_2 = d_1 - market.volatility * sqrt_t;
    const Real spot_df_factor = std::exp(-market.dividend_yield * expiry);
    const Real strike_df = discounted_strike(option, market);
    const Real pdf_d1 = math::standard_normal_pdf(d_1);

    Greeks output {};
    output.gamma = spot_df_factor * pdf_d1 / (market.spot * market.volatility * sqrt_t);
    output.vega = market.spot * spot_df_factor * pdf_d1 * sqrt_t;

    const Real common_theta = -market.spot * spot_df_factor * pdf_d1 * market.volatility / (2.0 * sqrt_t);

    if (option.type() == OptionType::Call) {
        output.delta = spot_df_factor * math::standard_normal_cdf(d_1);
        output.theta = common_theta
            - market.risk_free_rate * strike_df * math::standard_normal_cdf(d_2)
            + market.dividend_yield * market.spot * spot_df_factor * math::standard_normal_cdf(d_1);
        output.rho = option.strike() * expiry * std::exp(-market.risk_free_rate * expiry)
            * math::standard_normal_cdf(d_2);
    } else {
        output.delta = spot_df_factor * (math::standard_normal_cdf(d_1) - 1.0);
        output.theta = common_theta
            + market.risk_free_rate * strike_df * math::standard_normal_cdf(-d_2)
            - market.dividend_yield * market.spot * spot_df_factor * math::standard_normal_cdf(-d_1);
        output.rho = -option.strike() * expiry * std::exp(-market.risk_free_rate * expiry)
            * math::standard_normal_cdf(-d_2);
    }

    return output;
}

BlackScholesResult BlackScholesPricer::price_and_greeks(
    const VanillaOption& option,
    const BlackScholesMarketData& market)
{
    return {price(option, market), greeks(option, market)};
}

} // namespace qre::pricing
