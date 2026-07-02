# Finite-Difference PDE Pricing

The finite-difference module solves the Black-Scholes PDE on a spot/time grid:

```text
dV/dt + 0.5 * sigma^2 * S^2 * d2V/dS2 + (r - q) * S * dV/dS - rV = 0
```

It works backward from the terminal payoff at expiry by transforming to time-to-maturity direction `tau`.

```text
dV/dtau = 0.5 * sigma^2 * S^2 * d2V/dS2 + (r - q) * S * dV/dS - rV
```

## Schemes

The solver supports:

- Explicit finite difference
- Fully implicit finite difference
- Crank-Nicolson finite difference

Implicit and Crank-Nicolson schemes solve a tridiagonal linear system at each time step using the Thomas algorithm.

## Boundaries

At `S = 0`:

```text
call = 0
put  = K * exp(-r * tau)
```

At large `S`:

```text
call = Smax * exp(-q * tau) - K * exp(-r * tau)
put  = 0
```

For American options, each time step applies:

```text
V = max(continuation_value, immediate_exercise_value)
```

This gives an early-exercise boundary for American puts.

## Validation

The tests validate:

- Crank-Nicolson European calls and puts against Black-Scholes
- Implicit European calls against Black-Scholes
- Explicit European puts against Black-Scholes with a stable time grid
- American puts against the CRR binomial tree
- American calls without dividends against the matching European call
- Invalid grid configurations

