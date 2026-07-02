# QuantRiskEngine

Advanced C++20 options pricing and portfolio risk analytics engine.

This project is being built as a resume-grade quant/dev system: mathematically validated pricing models, clean C++ architecture, tests, benchmarks, and eventually portfolio-level risk.

## Current Milestone

Implemented:

- European vanilla call/put domain model
- Black-Scholes analytical pricing with continuous dividend yield
- Greeks: Delta, Gamma, Vega, Theta, Rho
- Implied volatility solver with Newton-Raphson and bisection fallback
- CRR binomial tree pricing for European and American vanilla options
- Trinomial tree pricing for European and American vanilla options
- American early exercise support
- Monte Carlo pricing for European, arithmetic Asian, digital cash-or-nothing, and knock-out barrier options
- Antithetic variates, control variates, standard errors, 95% confidence intervals, and parallel path simulation
- Finite-difference PDE pricing with explicit, implicit, and Crank-Nicolson schemes
- American option early exercise through PDE projection
- Volatility surface construction, total-variance interpolation, smiles, term structures, and calendar-arbitrage checks
- Heston stochastic-volatility Monte Carlo pricing for European vanilla options
- Correlated Brownian shocks and full-truncation Euler variance discretization
- Weighted Heston calibration objective against market option prices
- Vanilla option portfolio valuation, aggregate Greeks, scenarios, stress tests, VaR, and expected shortfall
- Batch Black-Scholes pricing, reusable thread pool, and latency-aware benchmark suite
- No-arbitrage price bound checks
- Unit tests using a dependency-free test harness
- CLI-style example executable
- Simple Black-Scholes throughput benchmark

## Build

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

On Windows, if CMake is not on `PATH`, use the full CMake path:

```powershell
& "C:\Program Files\CMake\bin\cmake.exe" -S . -B build
& "C:\Program Files\CMake\bin\cmake.exe" --build build
& "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
```

For the MSYS2 MinGW toolchain used during local verification:

```powershell
$env:PATH='C:\msys64\mingw64\bin;C:\msys64\usr\bin;' + $env:PATH
& "C:\Program Files\CMake\bin\cmake.exe" -S . -B build-msys -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER="C:\msys64\mingw64\bin\g++.exe" -DCMAKE_MAKE_PROGRAM="C:\msys64\mingw64\bin\mingw32-make.exe"
& "C:\Program Files\CMake\bin\cmake.exe" --build build-msys
& "C:\Program Files\CMake\bin\ctest.exe" --test-dir build-msys --output-on-failure
```

## Example

```bash
qre_price --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1
qre_price --type call --spot 100 --strike 100 --rate 0.05 --expiry 1 --implied-vol 10.45058357
qre_lattice --model crr --type put --exercise american --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --steps 500
qre_lattice --model trinomial --type put --exercise american --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --steps 500
qre_monte_carlo --product european --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --paths 100000 --steps 252 --seed 42
qre_monte_carlo --product asian --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --paths 100000 --steps 252 --seed 42 --control-variate true --threads 0
qre_monte_carlo --product digital --type call --payout 10 --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --paths 100000 --steps 252 --seed 42
qre_monte_carlo --product barrier --barrier-type up-and-out --barrier 130 --type call --spot 100 --strike 100 --rate 0.05 --vol 0.20 --expiry 1 --paths 100000 --steps 252 --threads 0
qre_pde --scheme crank-nicolson --type put --exercise american --spot 100 --strike 100 --rate 0.05 --dividend 0 --vol 0.20 --expiry 1 --spot-steps 400 --time-steps 800
qre_vol_surface --strike 105 --expiry 0.75
qre_heston --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --v0 0.04 --theta 0.04 --kappa 2 --xi 0.30 --rho -0.50 --expiry 1 --paths 100000 --steps 252
qre_portfolio_risk
qre_bs_benchmark
```

Sample output:

```text
Price: 10.45058357
Delta: 0.63683065
Gamma: 0.01876202
Vega: 37.52403469
Theta: -6.41402755
Rho: 53.23248155
```

Current smoke benchmark on the local Windows MSVC debug build:

```text
Benchmark: black_scholes_batch
Iterations: 1000
Batch size: 2048
Operations: 2048000
Elapsed seconds: 0.3687
Operations/sec: 5554532.4632
Latency p50 ms: 0.3543
Latency p95 ms: 0.4540
Latency p99 ms: 0.6211

Benchmark: black_scholes_batch_parallel
Iterations: 1000
Batch size: 2048
Operations: 2048000
Elapsed seconds: 0.2480
Operations/sec: 8259203.4869
Latency p50 ms: 0.2163
Latency p95 ms: 0.3235
Latency p99 ms: 0.4424
```

Sample lattice output:

```text
Model: crr
Price: 6.08881011
Steps: 500
Risk-neutral up probability: 0.50335432
```

Sample trinomial output:

```text
Model: trinomial
Price: 6.08886962
Steps: 500
Risk-neutral up probability: 0.25237741
Risk-neutral middle probability: 0.49998875
Risk-neutral down probability: 0.24763384
```

Sample Monte Carlo output:

```text
Product: european
Price: 10.47029862
Standard error: 0.04670374
95% confidence low: 10.37876098
95% confidence high: 10.56183626
Paths: 100000
Time steps: 252
Seed: 42
Antithetic variates: true
Control variate: false
Control variate beta: 0.00000000
Raw standard error: 0.04670374
Worker threads: 1
Elapsed seconds: 3.12028260
Paths/sec: 32048.37920770
```

Sample Asian Monte Carlo output with control variate:

```text
Product: asian
Price: 5.77624428
Standard error: 0.01377788
95% confidence low: 5.74924013
95% confidence high: 5.80324844
Paths: 100000
Time steps: 252
Seed: 42
Antithetic variates: true
Control variate: true
Control variate beta: 0.45440127
Raw standard error: 0.02520724
Worker threads: 12
Elapsed seconds: 0.50500100
Paths/sec: 198019.40986255
```

Sample digital Monte Carlo output:

```text
Product: digital
Price: 5.32098715
Standard error: 0.01493389
95% confidence low: 5.29171726
95% confidence high: 5.35025705
Paths: 100000
Time steps: 252
Seed: 42
Antithetic variates: true
Control variate: false
Worker threads: 1
```

Sample finite-difference PDE output:

```text
Scheme: crank-nicolson
Price: 6.08682090
Spot steps: 400
Time steps: 800
Spot max: 400.00000000
Spot step size: 1.00000000
Time step size: 0.00125000
```

Sample volatility surface output:

```text
Strike: 105.00000000
Expiry: 0.75000000
Volatility: 0.20856654
Total variance: 0.03262500
Used strike extrapolation: false
Used expiry extrapolation: false
Calendar arbitrage free: true
```

Sample Heston Monte Carlo output:

```text
Model: heston
Price: 10.33985098
Standard error: 0.04100432
95% confidence low: 10.25948399
95% confidence high: 10.42021798
Paths: 100000
Time steps: 252
Seed: 42
Antithetic variates: true
Worker threads: 1
Feller condition satisfied: true
```

Sample portfolio risk output:

```text
Portfolio value: 971.01610445
Delta: 70.92467274
Gamma: 1.26802070
Vega: 2840.13191978
Theta: -559.67669879
Rho: 5921.90041556
Scenario spot_down_10 P&L: -645.19545771
Scenario spot_up_10 P&L: 769.14737570
Historical 95% VaR: 351.46082775
Historical 95% expected shortfall: 351.46082775
Parametric 95% VaR: 146.97867320
Parametric 95% expected shortfall: 184.31718584
Monte Carlo 95% VaR: 141.47675388
Monte Carlo 95% expected shortfall: 176.21014831
```

## Roadmap

See [docs/roadmap.md](docs/roadmap.md).
See [docs/lattice_pricing.md](docs/lattice_pricing.md) for the CRR tree notes.
See [docs/monte_carlo.md](docs/monte_carlo.md) for Monte Carlo notes.
See [docs/finite_difference.md](docs/finite_difference.md) for PDE solver notes.
See [docs/volatility_surface.md](docs/volatility_surface.md) for volatility surface notes.
See [docs/stochastic_volatility.md](docs/stochastic_volatility.md) for Heston model notes.
See [docs/portfolio_risk.md](docs/portfolio_risk.md) for portfolio risk notes.
See [docs/performance_engineering.md](docs/performance_engineering.md) for batch pricing and benchmark notes.
