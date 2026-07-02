cmake_minimum_required(VERSION 3.20)

project(
    QuantRiskEngine
    VERSION 0.1.0
    DESCRIPTION "C++20 options pricing and portfolio risk analytics engine"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(qre
    src/instruments/path_dependent_options.cpp
    src/instruments/vanilla_option.cpp
    src/market/market_data.cpp
    src/market/volatility_surface.cpp
    src/math/normal.cpp
    src/performance/batch_pricing.cpp
    src/performance/benchmark.cpp
    src/performance/thread_pool.cpp
    src/pricing/binomial_tree.cpp
    src/pricing/black_scholes.cpp
    src/pricing/finite_difference.cpp
    src/pricing/heston_calibration.cpp
    src/pricing/heston_monte_carlo.cpp
    src/pricing/implied_volatility.cpp
    src/pricing/monte_carlo.cpp
    src/pricing/trinomial_tree.cpp
    src/risk/portfolio.cpp
)

target_include_directories(qre
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(qre PUBLIC cxx_std_20)
target_link_libraries(qre PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(qre PRIVATE /W4 /permissive-)
else()
    target_compile_options(qre PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(qre_price examples/price_vanilla.cpp)
target_link_libraries(qre_price PRIVATE qre)

add_executable(qre_lattice examples/price_lattice.cpp)
target_link_libraries(qre_lattice PRIVATE qre)

add_executable(qre_monte_carlo examples/price_monte_carlo.cpp)
target_link_libraries(qre_monte_carlo PRIVATE qre)

add_executable(qre_heston examples/price_heston.cpp)
target_link_libraries(qre_heston PRIVATE qre)

add_executable(qre_pde examples/price_pde.cpp)
target_link_libraries(qre_pde PRIVATE qre)

add_executable(qre_vol_surface examples/query_vol_surface.cpp)
target_link_libraries(qre_vol_surface PRIVATE qre)

add_executable(qre_portfolio_risk examples/portfolio_risk.cpp)
target_link_libraries(qre_portfolio_risk PRIVATE qre)

add_executable(qre_bs_benchmark benchmarks/black_scholes_benchmark.cpp)
target_link_libraries(qre_bs_benchmark PRIVATE qre)

enable_testing()

add_executable(qre_tests tests/test_black_scholes.cpp)
target_link_libraries(qre_tests PRIVATE qre)
add_test(NAME qre_tests COMMAND qre_tests)

add_executable(qre_lattice_tests tests/test_binomial_tree.cpp)
target_link_libraries(qre_lattice_tests PRIVATE qre)
add_test(NAME qre_lattice_tests COMMAND qre_lattice_tests)

add_executable(qre_trinomial_tests tests/test_trinomial_tree.cpp)
target_link_libraries(qre_trinomial_tests PRIVATE qre)
add_test(NAME qre_trinomial_tests COMMAND qre_trinomial_tests)

add_executable(qre_monte_carlo_tests tests/test_monte_carlo.cpp)
target_link_libraries(qre_monte_carlo_tests PRIVATE qre)
add_test(NAME qre_monte_carlo_tests COMMAND qre_monte_carlo_tests)

add_executable(qre_heston_monte_carlo_tests tests/test_heston_monte_carlo.cpp)
target_link_libraries(qre_heston_monte_carlo_tests PRIVATE qre)
add_test(NAME qre_heston_monte_carlo_tests COMMAND qre_heston_monte_carlo_tests)

add_executable(qre_heston_calibration_tests tests/test_heston_calibration.cpp)
target_link_libraries(qre_heston_calibration_tests PRIVATE qre)
add_test(NAME qre_heston_calibration_tests COMMAND qre_heston_calibration_tests)

add_executable(qre_finite_difference_tests tests/test_finite_difference.cpp)
target_link_libraries(qre_finite_difference_tests PRIVATE qre)
add_test(NAME qre_finite_difference_tests COMMAND qre_finite_difference_tests)

add_executable(qre_volatility_surface_tests tests/test_volatility_surface.cpp)
target_link_libraries(qre_volatility_surface_tests PRIVATE qre)
add_test(NAME qre_volatility_surface_tests COMMAND qre_volatility_surface_tests)

add_executable(qre_portfolio_risk_tests tests/test_portfolio_risk.cpp)
target_link_libraries(qre_portfolio_risk_tests PRIVATE qre)
add_test(NAME qre_portfolio_risk_tests COMMAND qre_portfolio_risk_tests)

add_executable(qre_performance_tests tests/test_performance.cpp)
target_link_libraries(qre_performance_tests PRIVATE qre)
add_test(NAME qre_performance_tests COMMAND qre_performance_tests)
