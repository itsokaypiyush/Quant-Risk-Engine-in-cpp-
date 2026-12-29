# RiskForge Phase 12 · local SQLite integration

The bridge reads the table produced by [Piyush's pipeline](https://github.com/itsokaypiyush/Quant-Risk-Engine-in-cpp-/blob/6d0e889c9015e5d48d64a6138cf9a1985d716429/scripts/pipeline.py).
It implements the [private price route](API_CONTRACTS.md) with Python 3.10+
and standard-library SQLite. Keep it on loopback. This preview has no TLS.
See [Phase 13 access controls](ACCESS.md) before starting protected staging.
Market mode requires separate user and provider credentials. Do not publish ports or data.

## Reproduce the handoff

Follow the [native build](../../api/README.md) first. Use three terminals at
the repository root with ports 8090, 8080 and 3000 free. No market download
or pipeline checkout is needed. Use a fresh directory for the sample.

**1. Serve a synthetic SQLite snapshot**

```powershell
python -B api/stage_sample.py build/demo-prices
python -B api/price_windows.py build/demo-prices/sample.db build/demo-prices/sessions.json --port 8090
```

**2. Connect the C++ API**

```powershell
./build/api/riskforge_api --staging 8090 synthetic
```

Visual Studio builds place the executable under build/api/Release. Staging
cannot be combined with the container listener. The health check reports the
configured source. Run an analysis to check actual connectivity.

**3. Pin the dashboard to the same revision**

```powershell
$env:NEXT_PUBLIC_RISKFORGE_SNAPSHOT = python -B api/price_windows.py build/demo-prices/sample.db build/demo-prices/sessions.json --describe
if ($LASTEXITCODE) { throw "Invalid snapshot" }
Set-Location web
npm ci
npm run build
npm start
```

This public setting contains only source, revision and date bounds. Never put
credentials or file paths there. For an ephemeral API port, set RISKFORGE_API_PORT
to the printed number before building and starting Next. The proxy always
uses 127.0.0.1. Check Data details against the bridge's printed revision.
An unset snapshot setting selects the original sample-v1 dashboard. Rebuild
after changing settings. Stop each process with Ctrl+C.

Expect 261 default returns and 10 exceedances in 201 historical forecasts with a
60-observation window. CTest's RiskForge.Staging compares analysis and backtest
results against the fixture, checks request isolation, removes an entire session
and simulates an outage. Market-profile tests use fabricated prices.

## What Piyush needs to confirm

Provide a consistent, permission-cleared SQLite snapshot and matching JSON
manifest privately. Keep them outside tracked files. The bridge reads
`prices(date TEXT, symbol TEXT, close REAL NOT NULL, PRIMARY KEY(date,symbol))`
at stored precision. It never runs extraction or writes to the database.

This proposed profile is illustrative. Replace the dates with **every expected
exchange session** from the first close through the published cutoff, including
sessions with no quotes. Deriving the calendar from prices would hide outages.

```json
{
  "source": "market",
  "currency": "INR",
  "calendar": "XNSE",
  "timezone": "Asia/Kolkata",
  "basis": "split_dividend_adjusted_close",
  "sessions": ["2025-01-02", "2025-01-03", "2025-01-06", "2025-01-07"]
}
```

- Confirm NIFTY50, RELIANCE, TCS and HDFCBANK, the common calendar, currency
  and adjustment policy. Check index treatment separately. SQLite alone
  cannot prove these attributes or the freshness of each symbol.
- Supply exchange-local dates. Timezone conversion happens upstream.
  Check a known corporate action and full-precision quotes against the source.
- Start the same bridge with the approved files. Use `--staging 8090 market`
  and run `--describe` with the same inputs. Reconcile effective dates,
  dropped sessions, reports and backtests with Piyush's output.
- Agree on retention and redistribution rights before shared deployment.

## Replay and failure behavior

One read-only SQLite query loads an in-memory snapshot at startup. Its revision
covers prices, sessions, timezone and metadata. Database changes become visible
after restart. A replaced pin returns 410. Archive both original files together
for long-term replay. The dashboard starts coverage at the second complete
common close so a prior price is available.

Missing cells become null. Only requested symbols determine prior prices and
dropped dates. The bridge accepts up to 20 symbols and 1,000 requested sessions
from a manifest of up to 10,000 dates. The API caps responses at 4 MiB and
sets a five-second client timeout. Only dates, symbols and an optional revision
cross the private boundary. Source mismatches fail. Outages and timeouts return
503 or 504. The API never substitutes synthetic prices for a failed request.
