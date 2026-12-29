# RiskForge · Phases 7–14

This PR brings the RiskForge dashboard, optional C++ API, SQLite integration
and local release rehearsal together for review. The existing C++17 engine,
CLI and Module 7 file reports remain available. The default build leaves the
HTTP service disabled. The default demo uses synthetic prices.

## Changes by phase

| Phase | What changed | Review guide |
| --- | --- | --- |
| 7 · Design | Defined the price, analysis and backtest contracts, including dates, units, gaps, errors and replay. Added executable examples. | [Architecture](ARCHITECTURE.md) and [API contracts](API_CONTRACTS.md) |
| 8 · Backend | Added an opt-in C++ API with validation, workload bounds, a synthetic provider and HTTP tests. Only the API build fetches cpp-httplib and nlohmann/json. | [Build and run](../../api/README.md) |
| 9 · Dashboard | Added Next.js and TypeScript portfolio editing, date selection, data provenance, stale-result warnings and metric export. | [Web setup](../../web/README.md) |
| 10 · Analytics | Added loss-model comparisons, signed risk shares, drawdown dates, volatility regimes and interactive backtests with a dated breach table. | [Analytics tests](../../web/tests/analytics.test.mjs) |
| 11 · Reports | Added four optional alert limits, equal weights, earlier-period comparisons and exports tied to the displayed snapshots. | [Report tests](../../web/tests/reports.test.mjs) |
| 12 · Data | Added a read-only SQLite bridge, pinned revisions and integration tests for missing prices, changed data, outages and portfolio isolation. | [Data handoff](STAGING.md) |
| 13 · Access | Separated user and provider credentials, added in-memory dashboard sign-in, per-user request limits and redacted audit events. | [Access and rotation](ACCESS.md) |
| 14 · Release | Packaged the synthetic services, added timing and rollback checks, and extended Ubuntu CI to run the rehearsal locally. | [Release guide](RELEASE.md) |

## Compatibility and data ownership

- Piyush's pipeline on `main` continues to own ingestion and SQLite writes.
  This branch predates that commit. The PR leaves its script and ignore rules
  unchanged. The bridge reads `prices(date, symbol, close)` at stored precision.
  It needs a separate manifest to identify sessions missing every quote.
- The price request contains symbols, dates and an optional revision. Portfolio
  weights, user tokens and alert limits stay out of the provider payload.
  A failed provider request never falls back to the synthetic fixture.
- The web API uses strict upper limits. Module 7 keeps its inclusive regime
  threshold and section-based CSV. Regression tests cover equality and the
  file header. Browser exports use the metric schema with snapshot metadata.

## Review and verification

1. Run `python docs/riskforge/check_contract.py` from the repository root.
2. Follow the [native build](../../api/README.md) with
   `-DRISKFORGE_BUILD_API=ON` and run CTest. The suite includes HTTP and
   staging tests alongside the engine and CLI checks.
3. Run `python -B release/rehearse.py` with a local Linux-container Docker
   engine. It starts a CSV baseline, switches to SQLite, and restores the
   baseline on the same loopback port. No registry push or hosted deployment occurs.

Local verification passed 68 CTest cases and nine frontend tests on each
packaged profile. The default portfolio produced 261 returns and 10 breaches
in 201 historical forecasts. A deliberately mismatched dashboard failed the
revision check and the runner restored the baseline. These checks use
synthetic data and exercise a local profile rollback.

## Decisions before public release

- **Piyush** — Please review the SQLite schema and confirm the four symbol IDs,
  exchange sessions, timezone, currency and corporate-action adjustments.
  Reconcile a permission-cleared snapshot with the [handoff](STAGING.md),
  including a known gap and the treatment of the index.
- **Project owners** — Agree on data rights, hosted identity, encrypted service
  transport, credential and audit retention, capacity and rollback targets.
  Verify the approved market stack in staging before directing traffic.

Merging the code and approving a public deployment are separate decisions.
