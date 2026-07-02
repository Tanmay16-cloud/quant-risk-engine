#include "qre/instruments/vanilla_option.hpp"
#include "qre/market/market_data.hpp"
#include "qre/pricing/black_scholes.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>

int main()
{
    const qre::VanillaOption option(qre::OptionType::Call, 100.0, 1.0);
    const qre::BlackScholesMarketData market {100.0, 0.05, 0.0, 0.20};
    constexpr int iterations = 2'000'000;

    qre::Real accumulator = 0.0;
    const auto start = std::chrono::steady_clock::now();

    for (int i = 0; i < iterations; ++i) {
        accumulator += qre::pricing::BlackScholesPricer::price(option, market);
    }

    const auto end = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration<double>(end - start).count();
    const auto prices_per_second = static_cast<double>(iterations) / elapsed;

    std::cout << std::fixed << std::setprecision(2)
              << "Iterations: " << iterations << '\n'
              << "Elapsed seconds: " << elapsed << '\n'
              << "Prices/sec: " << prices_per_second << '\n'
              << "Accumulator: " << accumulator << '\n';
}

