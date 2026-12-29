# Reusable implementation prompt · RiskForge Phase 7

Copy the following brief into a coding session at the repository root.

---

Act as the application architect for RiskForge, a portfolio-risk workspace built on the existing C++17 qre library. Deliver Phase 7, covering product identity, architecture and a proposed v1 API agreement that Piyush and the application team can implement independently.

1. Check Git status, the origin and the merged baseline. Use a separate RiskForge branch. Protect existing edits. Read PLAN.md and the current engine, market data, portfolio, report, backtest and demo code before making assumptions. Preserve both the Module 7 file API and the in-memory API.
2. Keep the plan and this prompt separate from implementation. Work under docs/riskforge. If a document already exists, check it against source and edit only what is needed. Keep all work local until explicitly asked to publish.
3. Write ARCHITECTURE.md. Define the RiskForge name and visual direction, the browser, application API, provider adapter, C++ engine and Piyush’s data service. Show who owns prices, alignment, weights, risk calculations, errors and storage. Explain how each side can use a fixture.
4. Write a standalone API_CONTRACTS.md for Piyush. Label endpoints as proposed. Specify methods, paths, inputs, outputs, types, defaults, units, inclusive dates, prior prices, calendar, currency, adjustment basis, symbols, revisions, missing prices, errors and retry behavior. Never expose database details, server paths or credentials to clients.
5. Cover price retrieval, analysis and backtesting. Include copyable JSON from the checked-in synthetic sample. Demonstrate a missing observation, reversed symbol order, an unavailable metric and a strict VaR exceedance boundary. Clearly separate fixture identifiers from real provider information. Do not fabricate live prices or claim a service is deployed.
6. Include acceptance cases for both teams, compatibility rules and questions requiring joint agreement. Supply an offline check using existing tools. Parse all JSON, compare sample prices and derived returns, and verify key calculations with the actual engine. Run the existing tests and inspect the final diff.
7. Report files, commands, measured outcomes, proposed assumptions and outstanding decisions. Do not install packages, implement Phase 8, deploy, push, merge or message Piyush without separate authorization.

Success means Piyush can implement the private endpoint from one Markdown file and the application team can implement a fixture client and dashboard without a live pipeline.
