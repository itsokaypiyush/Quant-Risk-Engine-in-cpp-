# RiskForge · product and architecture

**Portfolio risk, with the evidence behind it.** Start on a portfolio summary with the effective date and data quality visible. A user should be able to trace a risk number back to its symbols, observation window and price revision.

This is the Phase 7 design proposal. The existing library, demo and file workflow remain independently buildable. The HTTP services below are planned.

## Visual direction

Use the wordmark **RiskForge**, with a capital R and F. Pair it with a compact mark of three vertical bars around a shared baseline, one falling below it. Use a small solid square on the latest bar to indicate the observation date. Keep the name visible alongside the mark in navigation.

| Role | Design token | Use |
| --- | --- | --- |
| Canvas | `#0C121C` | Application background |
| Surface | `#152131` | Portfolio and chart surfaces |
| Primary text | `#EFF5FA` | Values and headings |
| Secondary text | `#B2C1D0` | Dates, axes and units |
| Accent | `#52DBBE` | Active controls and selected series |
| Caution | `#F3BD64` | Gaps, stale windows and unavailable estimates |
| Breach | `#FF8585` | Confirmed limit breaches |

Use system sans-serif and tabular digits. Label periods and units at the point of use. Pair colors with words and icons. Use an em dash and a readable explanation for missing metrics. Show percentages in the UI and retain decimals at the boundary. Show **Synthetic data** on every fixture view. Avoid implying that a higher return means lower risk.

## First interaction

1. Select symbols, enter signed weights and choose inclusive return dates. Display the current weight sum and inline validation.
2. Submit one analysis. Show a loading state tied to that request. Ignore responses from superseded requests.
3. Lead with the effective date, observations and dropped dates. Show historical VaR, CVaR, volatility and drawdown, followed by symbol contributions and alert details. A stale date stays visible even when no limit is breached.
4. Reuse the same revision, dates and weights for a backtest. Plot realized losses against forecasts. Provide a table alternative and label exceptions with dates.
5. On a failed refresh, label the previous result with its previous date and revision or clear it. Never attach an old result to new inputs.

## Component boundaries

```mermaid
flowchart LR
    UI[Browser] -->|analysis or backtest| API[RiskForge API]
    API -->|symbols and dates| Adapter[Price provider adapter]
    Adapter -->|private price request| Data[Piyush's data service]
    Data --> Storage[(Provider storage)]
    Adapter -. local mode .-> Sample[Contract fixture]
    API -->|validated window and weights| QRE[C++17 qre]
    QRE -->|metrics and forecasts| API
```

| Component | Owner | Responsibilities |
| --- | --- | --- |
| Data service | Piyush | Ingestion, adjustments, identifiers, calendar, validation, revisions and price retrieval. Own the schema and vendor choices independently. |
| Provider adapter | Application team | Substitute fixtures or transport without changing the engine. Verify the exact symbol set, prior row, dates, revision and units. Reject malformed upstream responses. |
| Application API | Application team | Validate requests, enforce workload limits, align prices, invoke qre, serialize availability, return safe errors and trace IDs. |
| Browser | Application team | Proposed Next.js and TypeScript client, form validation, accessible visualization and exports. No direct database or vendor access. |

### Engine integration

- Convert validated, symbol-keyed rows into an in-memory CSV stream using a fixed column order and locale-independent, round-trip numeric precision. Map null to an empty cell. Call [MarketData::fromCsv](../../src/MarketData.cpp) with DropRow. Use only requested assets so unrelated gaps cannot drop an observation.
- Construct [Portfolio](../../src/Portfolio.cpp) from the original named weights. Pass it with [RiskConfig](../../include/qre/RiskEngine.hpp) to [RiskEngine::run](../../src/RiskEngine.cpp). Use the dates of retained rows after the prior row for returns.
- Evaluate strict upper limits using [RiskReport::evaluateAlerts](../../src/RiskReport.cpp). For [Backtest::run](../../src/Backtest.cpp), map each zero-based forecast index to the same retained return dates. Keep all computations in the library.
- Preserve [Module 7](../../src/PeriodReport.cpp) for section-based CSV files, period comparisons and its inclusive regime threshold. It writes to disk. The HTTP interface uses the in-memory path and accepts no filesystem paths. The two alert conventions stay distinct.

## Operational decisions before implementation

The first slice is synchronous and read-only. Add explicit request size, history, simulation, deadline and concurrency budgets before hosting. Reject over-budget jobs before starting work. Treat fixture mode as an explicit local setting. A provider failure must never silently switch to synthetic data.

Use service identity and encrypted transport for deployed calls. Keep weights and alert limits inside the application boundary. Use request IDs, counts, duration and error codes for diagnostics. Exclude raw portfolios, price payloads and credentials from logs. No browser tokens go to the price provider. No portfolio persistence is needed for the first slice.

See [the proposed contract](API_CONTRACTS.md) for the payloads and review questions. Provider transport, hosting, service credentials and pricing rights remain joint decisions.
