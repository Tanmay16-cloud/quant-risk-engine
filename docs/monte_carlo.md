# Monte Carlo Pricing

The Monte Carlo engine simulates risk-neutral stock paths under geometric Brownian motion:

```text
dS = (r - q)Sdt + sigma S dW
```

The exact discrete step is:

```text
S_next = S * exp((r - q - 0.5 * sigma^2)dt + sigma * sqrt(dt) * Z)
```

Where:

- `r` is the risk-free rate
- `q` is the dividend yield
- `sigma` is volatility
- `Z` is a standard normal random draw
- `dt = T / time_steps`

Each simulated payoff is discounted back to today:

```text
price = exp(-rT) * average(payoff)
```

## Supported Products

- European vanilla calls and puts
- Arithmetic-average Asian calls and puts
- Cash-or-nothing digital calls and puts
- Up-and-out barrier calls and puts
- Down-and-out barrier calls and puts

Asian options use discrete monitoring at each simulated time step and average the simulated spot values after each step.

Digital options pay a fixed cash amount at expiry if the terminal spot is on the profitable side of the strike.

Barrier options use discrete monitoring at each simulated time step. A knock-out barrier that is already breached at the initial spot has zero value.

## Error Bars

The result includes:

- estimated price
- standard error
- 95% confidence interval
- path count
- time step count
- seed
- whether antithetic variates were enabled
- whether a control variate was used
- estimated control-variate beta
- raw standard error before control-variate adjustment
- resolved worker thread count
- elapsed seconds
- simulated paths per second

The confidence interval is:

```text
price +/- 1.959963984540054 * standard_error
```

## Antithetic Variates

When antithetic variates are enabled, each generated shock vector `Z` is paired with `-Z`.

This often reduces variance because the paired paths partially cancel random noise while preserving the same risk-neutral distribution.

## Control Variates

When control variates are enabled, the engine simulates a matching European vanilla payoff on the same path and uses its analytical Black-Scholes price as the known expected value.

The adjusted discounted payoff is:

```text
X_adjusted = X - beta * (Y - E[Y])
```

Where:

- `X` is the target discounted payoff
- `Y` is the matching European discounted payoff from the same path
- `E[Y]` is the Black-Scholes price of that matching European option
- `beta = cov(X, Y) / var(Y)` is estimated from the simulated sample

For a European vanilla option, the target and control are the same payoff, so the estimator collapses to the analytical Black-Scholes price. For Asian and barrier options, the control is not exact, but it can substantially reduce standard error when the payoff is correlated with the matching European option.

## Parallel Simulation

The engine can split path generation across multiple worker threads.

```text
worker_threads = 1   single-threaded deterministic default
worker_threads = N   run with N workers, capped by path count
worker_threads = 0   use available hardware concurrency
```

Each worker receives its own random-number generator seeded from the base seed and worker index. Worker-local payoff sums are merged at the end, so the final estimator uses the same variance and control-variate math as the single-threaded engine.
