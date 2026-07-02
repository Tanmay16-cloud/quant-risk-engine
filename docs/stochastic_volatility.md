# Stochastic Volatility

Phase 6 begins with a Monte Carlo Heston model for European vanilla options.

The implemented risk-neutral dynamics are:

```text
dS_t = (r - q) S_t dt + sqrt(v_t) S_t dW^S_t
dv_t = kappa (theta - v_t) dt + xi sqrt(v_t) dW^v_t
corr(dW^S_t, dW^v_t) = rho
```

where:

- `v0` is the initial variance.
- `theta` is the long-run variance.
- `kappa` is the mean-reversion speed.
- `xi` is the volatility of variance.
- `rho` is the instantaneous spot/variance Brownian correlation.

## Discretization

The variance process uses full-truncation Euler:

```text
v_plus = max(v, 0)
v_next = v + kappa * (theta - v_plus) * dt + xi * sqrt(v_plus * dt) * z_v
```

The spot process is stepped in log form with the same truncated variance:

```text
S_next = S * exp((r - q - 0.5 * v_plus) * dt + sqrt(v_plus * dt) * z_s)
```

Correlated shocks are generated from two independent standard normals:

```text
z_s = rho * z_v + sqrt(1 - rho^2) * z_independent
```

Antithetic variates flip both independent normal draws, preserving the target correlation.

## Constant-Variance Check

When `xi = 0` and `v0 = theta = sigma^2`, the model reduces to geometric Brownian motion with volatility `sigma`.
The Heston test suite uses this collapse to validate prices against the Black-Scholes analytical result.

## CLI

```powershell
qre_heston --type call --spot 100 --strike 100 --rate 0.05 --dividend 0 --v0 0.04 --theta 0.04 --kappa 2 --xi 0.30 --rho -0.50 --expiry 1 --paths 100000 --steps 252
```

`--threads 0` uses hardware concurrency. The CLI reports the Monte Carlo price, standard error, confidence interval, throughput, and whether the Feller condition is satisfied.

## Calibration Objective

`HestonCalibrationObjective` evaluates a candidate Heston parameter set against a set of market option prices.
Each quote contains option type, strike, expiry, market price, and a positive weight.

The objective value is:

```text
sum_i weight_i * (model_price_i - market_price_i)^2
```

The result also reports unweighted RMSE, weighted RMSE, max absolute pricing error, and per-quote model prices/errors.
The current implementation intentionally stops at the objective layer; an optimizer can now be added on top without changing quote validation or diagnostics.

The Monte Carlo seed is fixed by the supplied `MonteCarloConfig`, so repeated evaluations are deterministic for a given candidate and quote set.
