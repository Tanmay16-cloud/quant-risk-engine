# Volatility Surface

The volatility surface stores an implied-volatility grid by expiry and strike.

```text
expiry -> strike -> implied volatility
```

The implementation requires a complete rectangular grid. This keeps interpolation predictable and makes arbitrage checks straightforward.

## Total Variance

Interpolation is performed on total variance:

```text
total_variance = volatility^2 * expiry
```

This is more natural than interpolating raw volatility across maturity, because variance scales with time.

For a query at strike `K` and expiry `T`:

1. Interpolate total variance across strike at each relevant expiry.
2. Interpolate total variance across expiry.
3. Convert back to volatility:

```text
volatility = sqrt(total_variance / T)
```

## Extrapolation

Strike extrapolation is flat at the nearest available strike.

Expiry extrapolation uses:

- short end: linear interpolation between `(T=0, total_variance=0)` and the first expiry
- long end: flat volatility from the last expiry

The query result reports whether strike or expiry extrapolation was used.

## Smile And Term Structure

The surface can return:

- a smile for a requested expiry
- a term structure for a requested strike

Both are generated from the same total-variance interpolation logic used by direct queries.

## Calendar-Arbitrage Check

For each strike, total variance should not decrease as expiry increases:

```text
sigma(T2, K)^2 * T2 >= sigma(T1, K)^2 * T1
```

The surface reports calendar-arbitrage violations with the affected strike, expiries, and total-variance values.

