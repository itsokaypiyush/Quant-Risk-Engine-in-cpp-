# RiskForge delivery plan

**Goal** — A user selects a portfolio and a date range, reviews risk and the quality of the underlying observations, then tests a forecast against past returns. Piyush can develop his data pipeline while the application team works from the same examples.

**Starting point** — The C++17 library and Module 7 CLI are on `main` at `2239ff0`. RiskForge Phase 7 is a product design milestone. The existing C++ Module 7 remains the file reporting workflow. The new service will call the in-memory engine.

## Phase 7 work order

| Step | Work | Completion check |
| --- | --- | --- |
| 1. Plan | Record scope, ownership, sequencing and a reusable prompt before design. | This plan and [the prompt](PROMPT.md) are committed separately. |
| 2. Inventory | Trace price parsing, weights, daily returns, model availability, alerts and backtest indices in the merged library. | Each proposed endpoint maps to a provider responsibility or an existing calculation. |
| 3. Identity and architecture | Define the product name, visual conventions, data flow, trust boundaries and failure states. | [Architecture](ARCHITECTURE.md) shows where to substitute a fixture for the data service. |
| 4. Contracts | Describe one private price service and a browser-facing analytics API. Include dates, units, versioning, data revisions, validation, errors and examples. | [The handoff](API_CONTRACTS.md) is understandable as a standalone file. |
| 5. Verify | Parse example JSON, match every price to the checked-in synthetic CSV and check missing dates, date alignment, return math and API expectations. | A repeatable local check passes. The existing C++ suite stays green. |
| 6. Review | Ask Piyush to confirm symbol identifiers, adjustment policy, calendar, snapshot retention and transport. | Record agreement or amend examples before either team freezes v1. |

Phase 7 ends at a proposed contract and verification assets. No production endpoint, cloud account, deployment, new runtime dependency or data vendor is required.

## Parallel work after handoff

| Owner | First deliverable | Test without the other team |
| --- | --- | --- |
| Piyush · data engineering | Translate provider data into adjusted daily windows with canonical symbols, a prior observation, gaps and immutable revisions. | Reproduce the handoff window from the sample and return documented errors for invalid queries. |
| Application backend | Define a price provider interface, fixture implementation and C++ adapter. Start with the smallest request that produces historical VaR. | Inject the sample window, check symbol order, as-of date, unavailable metrics and failures. |
| Application frontend | Build portfolio input, results, provenance, warnings and unavailable states. | Replay the public analysis and error examples without a database or running C++ service. |
| Joint | Exchange fixtures, agree on a version, then connect a staging provider. | Matching requests give the same dated returns, metrics and diagnostics in fixture and staging modes. |

## Delivery sequence

| Phase | Scope and dependency | Exit criteria |
| --- | --- | --- |
| 8 · Backend | After v1 review, wrap the library in a C++ service. Select HTTP and JSON libraries with approval. Validate input before fetching or simulating. | A local API returns the example analysis and backtest, maps failures, enforces budgets and leaves both CLI modes intact. |
| 9 · Frontend | In parallel with 8, scaffold the proposed Next.js/TypeScript workspace against contract fixtures. | Accessible portfolio editor, date controls, summary, loading, stale, empty and error states work on desktop and mobile. |
| 10 · Analytics | Use verified series and units from 8–9. Design simulation or volatility series contracts separately if required. | Drawdown, risk contributions, regimes and breaches reconcile with the engine. Missing values stay visible. |
| 11 · Portfolio and reports | Add editable allocations, thresholds, export and period comparisons. | Exports reconcile with the displayed snapshot, both CSV schemas are distinguished, alert equality is tested. |
| 12 · Data integration | Replace the fixture provider with Piyush’s staging service. | Verify adjusted prices, time zones, missing sessions, immutable replay, provider failures and isolation of portfolio weights. |
| 13 · Access and security | Before private data or public exposure, agree on identity, service credentials, retention, limits and audit policy. | Test user isolation, redaction, rate limits, input limits and credential rotation in staging. |
| 14 · Release | Package approved services, run end-to-end tests, benchmark agreed workloads and rehearse rollback. | Windows and Linux tests pass, staging smoke tests and rollback succeed, owners approve publishing. |

## Decisions that affect delivery

- Keep the engine and CLI buildable without a web stack. Develop in feature branches and review changes before merging.
- Start with a daily, single-currency portfolio on one trading calendar. FX conversion and mixed calendars need explicit semantics.
- A revised historical series can change results. Record the source revision and require replay for comparisons. Avoid claiming point-in-time validity from a revised snapshot alone.
- Benchmark simulation and rolling-fit costs before publishing limits. If synchronous jobs exceed the agreed budget, design asynchronous jobs separately.
- Use synthetic data until appropriate price inputs and redistribution rights are established. Do not send private holdings to a data vendor.
