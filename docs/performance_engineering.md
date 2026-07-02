# Performance Engineering

Phase 8 adds reusable performance infrastructure for batch pricing and benchmark reporting.

## Batch Pricing

`VanillaBatchInput` uses a struct-of-arrays layout:

- option types
- spots
- strikes
- expiries
- rates
- dividend yields
- volatilities

This layout keeps each market or contract field contiguous, which is friendlier to repeated batch scans than a vector of rich option/market objects.

`BlackScholesBatchPricer` supports:

- sequential batch prices
- parallel batch prices
- sequential prices plus Greeks
- parallel prices plus Greeks

The scalar `BlackScholesPricer` remains the source of pricing truth; the batch layer focuses on throughput and data movement.

## Thread Pool

`ThreadPool` is a small reusable fixed-size worker pool with:

- `submit` for one-off tasks returning futures
- `parallel_for` for chunked indexed work
- hardware-concurrency resolution when worker count is `0`

Batch pricing overloads can accept an existing pool so benchmark loops do not repeatedly create worker threads.

## Benchmark Suite

`BenchmarkSuite` measures batch Black-Scholes throughput and reports:

- iterations
- batch size
- total operations
- elapsed seconds
- operations per second
- checksum
- latency min/mean/p50/p95/p99/max

Percentiles use nearest-rank selection over per-iteration latency samples.

## CLI

```powershell
qre_bs_benchmark
```

The benchmark executable now runs sequential and pooled-parallel batch Black-Scholes pricing over a generated vanilla option batch.

