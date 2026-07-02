# Portfolio Risk

Phase 7 adds a vanilla-options portfolio layer on top of the existing Black-Scholes pricer.

## Position Book

`qre::risk::Portfolio` stores named European vanilla option positions.
Each `PortfolioPosition` has:

- position id
- option contract
- signed quantity

Positive quantities are long positions and negative quantities are shorts.

## Valuation And Greeks

`Portfolio::value_and_greeks` returns:

- total portfolio value
- aggregate Delta, Gamma, Vega, Theta, and Rho
- per-position unit price, market value, unit Greeks, and Greek contribution

All values are computed by full revaluation through `BlackScholesPricer`.

## Scenario And Stress Testing

`ScenarioAnalyzer` applies spot, rate, dividend-yield, and volatility shocks to a base market.
Single scenarios return revalued portfolio value, P&L, and scenario Greeks.
Stress tests are vectors of named scenarios evaluated with the same machinery.

## VaR And Expected Shortfall

`ValueAtRiskCalculator` supports:

- VaR and expected shortfall from arbitrary P&L samples
- historical VaR from spot-return history using full portfolio revaluation
- delta-normal parametric VaR from aggregate portfolio Delta
- Monte Carlo VaR from simulated GBM spot moves and full portfolio revaluation

P&L is converted to loss as `loss = -pnl`.
VaR is the nearest-rank loss quantile at the requested confidence level.
Expected shortfall is the average loss in the tail at or beyond that VaR point.

## Example

```powershell
qre_portfolio_risk
```

The example builds a small call/put book and prints valuation, aggregate Greeks, spot scenarios, historical VaR, parametric VaR, Monte Carlo VaR, and expected shortfall.

