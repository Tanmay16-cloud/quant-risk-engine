#include "qre/performance/batch_pricing.hpp"

#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include <cmath>

namespace qre::performance {

namespace {

void validate_same_size(std::size_t expected, std::size_t actual, const char* name)
{
    if (actual != expected) {
        throw DomainError(std::string(name) + " size must match batch size");
    }
}

VanillaOption option_at(const VanillaBatchInput& input, std::size_t index)
{
    return VanillaOption(
        input.option_types[index],
        input.strikes[index],
        input.expiries[index]);
}

BlackScholesMarketData market_at(const VanillaBatchInput& input, std::size_t index)
{
    return {
        input.spots[index],
        input.risk_free_rates[index],
        input.dividend_yields[index],
        input.volatilities[index]
    };
}

void price_range(
    const VanillaBatchInput& input,
    std::vector<Real>& prices,
    std::size_t begin,
    std::size_t end)
{
    for (std::size_t index = begin; index < end; ++index) {
        prices[index] = pricing::BlackScholesPricer::price(
            option_at(input, index),
            market_at(input, index));
    }
}

void price_and_greeks_range(
    const VanillaBatchInput& input,
    BatchPricingResult& result,
    std::size_t begin,
    std::size_t end)
{
    for (std::size_t index = begin; index < end; ++index) {
        const auto priced = pricing::BlackScholesPricer::price_and_greeks(
            option_at(input, index),
            market_at(input, index));
        result.prices[index] = priced.price;
        result.greeks[index] = priced.greeks;
    }
}

} // namespace

std::size_t VanillaBatchInput::size() const noexcept
{
    return option_types.size();
}

void VanillaBatchInput::validate() const
{
    const std::size_t batch_size = size();
    if (batch_size == 0U) {
        throw DomainError("batch pricing input must contain at least one option");
    }

    validate_same_size(batch_size, spots.size(), "spots");
    validate_same_size(batch_size, strikes.size(), "strikes");
    validate_same_size(batch_size, expiries.size(), "expiries");
    validate_same_size(batch_size, risk_free_rates.size(), "risk-free rates");
    validate_same_size(batch_size, dividend_yields.size(), "dividend yields");
    validate_same_size(batch_size, volatilities.size(), "volatilities");

    for (std::size_t index = 0; index < batch_size; ++index) {
        static_cast<void>(option_at(*this, index));
        market_at(*this, index).validate();
    }
}

std::vector<Real> BlackScholesBatchPricer::price(const VanillaBatchInput& input)
{
    input.validate();

    std::vector<Real> prices(input.size());
    price_range(input, prices, 0U, input.size());
    return prices;
}

std::vector<Real> BlackScholesBatchPricer::price_parallel(
    const VanillaBatchInput& input,
    unsigned int worker_threads)
{
    input.validate();

    ThreadPool pool(worker_threads);
    return price_parallel(input, pool);
}

std::vector<Real> BlackScholesBatchPricer::price_parallel(
    const VanillaBatchInput& input,
    ThreadPool& thread_pool)
{
    input.validate();

    std::vector<Real> prices(input.size());
    thread_pool.parallel_for(0U, input.size(), [&](std::size_t index) {
        price_range(input, prices, index, index + 1U);
    });
    return prices;
}

BatchPricingResult BlackScholesBatchPricer::price_and_greeks(const VanillaBatchInput& input)
{
    input.validate();

    BatchPricingResult result;
    result.prices.resize(input.size());
    result.greeks.resize(input.size());
    price_and_greeks_range(input, result, 0U, input.size());
    return result;
}

BatchPricingResult BlackScholesBatchPricer::price_and_greeks_parallel(
    const VanillaBatchInput& input,
    unsigned int worker_threads)
{
    input.validate();

    ThreadPool pool(worker_threads);
    return price_and_greeks_parallel(input, pool);
}

BatchPricingResult BlackScholesBatchPricer::price_and_greeks_parallel(
    const VanillaBatchInput& input,
    ThreadPool& thread_pool)
{
    input.validate();

    BatchPricingResult result;
    result.prices.resize(input.size());
    result.greeks.resize(input.size());

    thread_pool.parallel_for(0U, input.size(), [&](std::size_t index) {
        price_and_greeks_range(input, result, index, index + 1U);
    });
    return result;
}

} // namespace qre::performance
