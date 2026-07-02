# Advanced Project Roadmap

## Phase 1: Analytical Vanilla Pricing

- Black-Scholes pricing
- Greeks
- Implied volatility
- Numerical validation against known benchmark values
- CLI demo and tests

## Phase 2: Lattice Pricing

- CRR binomial tree: complete
- Trinomial tree: complete
- American option early exercise: complete
- Convergence analysis versus Black-Scholes: complete

## Phase 3: Monte Carlo Engine

- Geometric Brownian Motion path generation: complete
- European, Asian, digital, and barrier options: complete
- Antithetic variates: complete
- Control variates: complete
- Confidence intervals and standard errors: complete
- Parallel path simulation: complete

## Phase 4: Finite Difference PDE Solver

- Explicit finite difference: complete
- Implicit finite difference: complete
- Crank-Nicolson method: complete
- Tridiagonal solver: complete
- Boundary condition testing: complete
- American early exercise boundary: complete

## Phase 5: Volatility Surface

- Implied vol grid by strike and expiry: complete
- Strike and maturity interpolation: complete
- Total variance interpolation: complete
- Smile and term-structure queries: complete
- Static arbitrage sanity checks: complete

## Phase 6: Stochastic Volatility

- Heston Monte Carlo simulator: complete
- Correlated Brownian motions: complete
- Full truncation Euler discretization: complete
- Calibration objective against market option prices: complete

## Phase 7: Portfolio Risk

- Position book and portfolio valuation: complete
- Aggregate Greeks: complete
- Scenario analysis: complete
- Stress tests: complete
- Historical VaR: complete
- Parametric VaR: complete
- Monte Carlo VaR: complete
- CVaR / expected shortfall: complete

## Phase 8: Performance Engineering

- Batch pricing: complete
- Thread pool for simulations: complete
- Cache-aware data layout: complete
- Benchmark suite: complete
- p50/p95/p99 latency reporting: complete
