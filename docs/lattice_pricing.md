# Lattice Pricing

The Cox-Ross-Rubinstein binomial tree prices an option by discretizing the stock path into up/down moves, then working backward from terminal payoffs to today's price.

For each time step:

```text
dt = T / N
u  = exp(sigma * sqrt(dt))
d  = 1 / u
p  = (exp((r - q) * dt) - d) / (u - d)
df = exp(-r * dt)
```

Where:

- `T` is time to expiry
- `N` is the number of tree steps
- `sigma` is volatility
- `r` is the continuously compounded risk-free rate
- `q` is the continuous dividend yield
- `p` is the risk-neutral probability of an up move
- `df` is the discount factor per step

Terminal nodes are initialized with payoff:

```text
call = max(S - K, 0)
put  = max(K - S, 0)
```

Then the tree is rolled backward:

```text
continuation = df * (p * value_up + (1 - p) * value_down)
```

For European options, the node value is the continuation value.

For American options, early exercise is allowed:

```text
node_value = max(continuation, immediate_exercise_value)
```

This is why a CRR tree can price American puts, while the analytical Black-Scholes implementation in this project is restricted to European options.

## Trinomial Tree

The trinomial tree extends the same idea, but each node has three branches:

```text
up
middle
down
```

This implementation uses a recombining trinomial tree with:

```text
u = exp(sigma * sqrt(2dt))
d = 1 / u
m = 1
```

The probabilities are computed using a standard moment-matching construction:

```text
pu = ((exp((r - q)dt / 2) - exp(-sigma * sqrt(dt / 2))) /
      (exp( sigma * sqrt(dt / 2)) - exp(-sigma * sqrt(dt / 2))))^2

pd = ((exp( sigma * sqrt(dt / 2)) - exp((r - q)dt / 2)) /
      (exp( sigma * sqrt(dt / 2)) - exp(-sigma * sqrt(dt / 2))))^2

pm = 1 - pu - pd
```

Rollback is similar to the binomial tree:

```text
continuation = df * (pu * value_up + pm * value_middle + pd * value_down)
```

For American options:

```text
node_value = max(continuation, immediate_exercise_value)
```

## Current Validation

- European call tree price converges to Black-Scholes analytical price
- European put tree price converges to Black-Scholes analytical price
- American put is worth at least the corresponding European put
- American call without dividends matches the European call
- Invalid tree configuration, such as zero steps, is rejected
- Trinomial probabilities are validated and sum to one
