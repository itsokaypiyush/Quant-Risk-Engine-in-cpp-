# RiskForge web preview

This Next.js and TypeScript dashboard uses the [Phase 8 C++ API](../api/README.md)
and the repository's synthetic prices. No live market data or accounts are involved.

## Run locally

Start the API from the repository root using its native or Docker instructions.
Verify that http://127.0.0.1:8080/healthz reports synthetic mode. In a second
terminal, run these commands from the repository root with Node.js and npm.

```powershell
cd web
npm ci
npm run typecheck
npm run build
npm start
```

Open [RiskForge](http://127.0.0.1:3000). Use `npm run dev` instead of build and
start for development. Stop each process with Ctrl+C. The Next.js server forwards
the analysis and backtest routes to port 8080 on its own loopback interface.

## Dashboard conventions

- The default illustration weights TECH 40%, BANK 25%, ENERGY 20% and INDEX 15%
  from Nov 25, 2024 through Nov 24, 2025. Enter percentages totaling 100.
  Zero excludes a symbol. Negative weights represent shorts. The allocation
  ring sizes positions by absolute weight and labels their signed weights.
- The optional daily historical VaR alert uses a strict upper limit in percent.
  Inspect the observation count to see dropped dates and the price revision.
  A failed refresh labels any previous result and does not substitute new data.
- Chart ranges use the latest 21, 63 or 126 observations. Performance and drawdown
  restart from unit wealth for each range. Summary cards and CSV export always
  cover the full selected dates. Hover or focus the chart and use arrow keys.
- Risk metrics lists available results and reasons for unavailable estimates.
  CSV export includes snapshot metadata and raw values. The preview uses
  one-period simulations and an illustrative 1% EVT loss threshold.
- Historical, parametric, EWMA, GARCH and HMM backtests use the same price
  revision. ARCH needs additional model parameters and is outside this UI.
  GARCH and HMM may require shorter date ranges to meet local compute limits.

## Acceptance example

Use TECH 60%, BANK 40%, other assets at zero, March 10–15, 2023, 95% confidence
and a 2% VaR alert. Expect three returns, one dropped date, historical VaR of
about 2.35% and CVaR of about 2.63%. A two-observation historical window
gives one forecast and one exceedance. This example checks wiring only.
See the [contract](../docs/riskforge/API_CONTRACTS.md).

## Interactive analytics

Switch between VaR and CVaR to compare one-session losses. The regime panel shows
the last filtered probabilities. Drawdown dates use the full retained series,
starting at wealth 1. Recovery is the first close back at or above the peak.
The signed contribution bars use the same scale across holdings.

Run a backtest and move across the plot or use arrow keys, Home and End.
Loss is the negative of the realized return. The red markers and the Breaches
filter use the engine's flags. Selecting a date in the table updates the chart.

Run the analytics checks in the web directory with Node 24 or newer.
Set the optional URL for the integration test against the synthetic API.
Leave it unset for the five offline tests.

```powershell
$env:RISKFORGE_TEST_URL = 'http://127.0.0.1:8080/api'
npm test
```
