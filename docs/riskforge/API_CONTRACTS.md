# RiskForge API contracts · v1 proposal

**For Piyush and the application team · Phase 7 · draft for joint review**

Piyush, the first handoff is **one private endpoint** returning daily prices. You can implement section 1 and the errors in section 4 without building any risk calculations. We will implement sections 2 and 3 against your example response. You control ingestion, storage and provider selection. We own portfolio inputs, the adapter, C++ calculations and UI.

These routes are proposed. No server is running yet. All price examples come from the repository’s synthetic `data/sample_prices.csv`. Dates and numbers in the examples are test fixtures. The source, calendar, currency placeholder and revision labels are local conventions.

| Caller → owner | Method and path | Purpose |
| --- | --- | --- |
| Application → Piyush | POST `/internal/v1/price-windows` | Fetch one immutable daily price window |
| Browser → application | POST `/api/v1/analyses` | Compute portfolio returns, metrics and alerts |
| Browser → application | POST `/api/v1/backtests` | Replay one-period VaR forecasts |

All operations are read-only. Use UTF-8 JSON, `Content-Type: application/json` and HTTP 200 on success. Examples are complete request and response bodies. All fields are required unless marked optional. Reject duplicate JSON keys, unknown request fields and non-finite numbers. Consumers ignore additive response fields. Use a new major path version for breaking changes, including changed units or missing-value semantics.

## 1. Price windows · Piyush implements

**POST /internal/v1/price-windows**

**Price request**

```json
{
  "symbols": [
    "TECH",
    "BANK"
  ],
  "start": "2023-03-10",
  "end": "2023-03-15",
  "revision": "sample-v1"
}
```

**Price response**

```json
{
  "revision": "sample-v1",
  "source": "synthetic",
  "currency": "XXX",
  "calendar": "sample-weekdays",
  "basis": "synthetic",
  "prior": {"date": "2023-03-09", "prices": {"BANK": 304.13, "TECH": 443.48}},
  "rows": [
    {"date": "2023-03-10", "prices": {"BANK": 299.01, "TECH": 449.77}},
    {"date": "2023-03-13", "prices": {"BANK": null, "TECH": 451.29}},
    {"date": "2023-03-14", "prices": {"BANK": 301.77, "TECH": 461.46}},
    {"date": "2023-03-15", "prices": {"BANK": 293.35, "TECH": 449.83}}
  ]
}
```

### Request rules

- `symbols` is a nonempty array of unique, case-sensitive canonical strings. Proposed format is `^[A-Za-z0-9][A-Za-z0-9._:-]*$`. Reserve `PORTFOLIO` for aggregate metrics. No aliases or implicit case conversion. An ambiguous, unknown or delisted identifier must never silently resolve to a different instrument.
- `start` and `end` are valid inclusive return dates in YYYY-MM-DD format with start ≤ end. Interpret dates in the shared trading calendar, without UTC date conversion. Non-trading dates produce no rows. Frequency is daily.
- `revision` is an optional opaque nonempty string. Omit it for the latest complete published snapshot. Always echo the actual immutable revision. A pinned request must give identical data and metadata or a revision error. Corrections create a new revision. Never silently fall back to latest.
- No weights, risk thresholds, user IDs, database credentials or file paths cross this boundary. V1 uses one bounded response per request. Reject oversized windows explicitly. Never truncate or paginate silently.

### Response rules

| Field | Type | Meaning |
| --- | --- | --- |
| revision | string | Snapshot ID shared across all rows and symbols, including the prior row |
| source | string | `synthetic` for fixtures or `market` for approved market data |
| currency | string | One three-letter quote currency. `XXX` is reserved here for the synthetic fixture |
| calendar | string | Stable provider calendar identifier with agreed session dates |
| basis | string | `split_dividend_adjusted_close` for market data, `synthetic` for this fixture |
| prior | row | Last complete common close strictly before start. Include every requested symbol |
| rows | row[] | Exactly one row per expected session in range, strictly increasing, no duplicates |

A row has a `date` string and a `prices` object keyed by **exactly** the requested symbols. Each cell is a positive finite number or explicit JSON null. Missing keys, zeros and negative values are invalid. Do not round to two decimals or convert currencies. Preserve source precision. The order of keys never determines weights.

**Data quality.** Reject mixed calendars, mixed currencies and unadjusted market series. Return missing quotes as null, including a fully missing expected session. Never interpolate or forward-fill. Reject a request beyond published coverage with `DATA_NOT_READY`. For a published session with a known missing quote use null. If no complete prior close exists, return `NO_PRIOR_PRICE`. If the range has no complete session, return `INSUFFICIENT_HISTORY`.

**Application alignment.** The adapter prepends prior, drops every in-range row with a null for a requested symbol and records its date. Gaps in unrelated symbols have no effect. A return after a gap spans the prior retained close to the new close. Assign it to the later date. Prior supplies the base price only. Set `as_of_date` to the last retained session, even when earlier than end. Show all dropped dates. No synthetic fallback for unavailable live data.

For the fixture, BANK is missing on March 13. Use March 10 as the base for March 14. The first return is `0.6 × (449.77 / 443.48 − 1) + 0.4 × (299.01 / 304.13 − 1)`. Only three returns survive.

## 2. Portfolio analysis · application implements

**POST /api/v1/analyses**

**Analysis request**

```json
{
  "start": "2023-03-10",
  "end": "2023-03-15",
  "revision": "sample-v1",
  "weights": {
    "TECH": 0.6,
    "BANK": 0.4
  },
  "confidence": 0.95,
  "metrics": [
    "historical_var",
    "historical_cvar",
    "evt_var"
  ],
  "limits": {
    "historical_var": 0.02
  }
}
```

**Analysis response**

```json
{
  "revision": "sample-v1",
  "source": "synthetic",
  "as_of_date": "2023-03-15",
  "observations": 3,
  "dropped_dates": [
    "2023-03-13"
  ],
  "returns": [
    {"date": "2023-03-10", "value": 0.0017760041773137837},
    {"date": "2023-03-14", "value": 0.01928682146692955},
    {"date": "2023-03-15", "value": -0.02628238850841573}
  ],
  "metrics": [
    {
      "name": "historical_var",
      "scope": "PORTFOLIO",
      "value": 0.023476549239842777,
      "status": "ok",
      "note": ""
    },
    {
      "name": "historical_cvar",
      "scope": "PORTFOLIO",
      "value": 0.02628238850841573,
      "status": "ok",
      "note": ""
    },
    {
      "name": "evt_var",
      "scope": "PORTFOLIO",
      "value": null,
      "status": "unavailable",
      "note": "no EVT loss threshold supplied"
    }
  ],
  "alerts": [
    {
      "metric": "historical_var",
      "value": 0.023476549239842777,
      "limit": 0.02,
      "date": "2023-03-15"
    }
  ]
}
```

### Shared application request fields

| Field | Validation and default |
| --- | --- |
| start, end, revision | Same semantics as section 1. Revision is optional. Pin the returned revision for comparisons and backtests |
| weights | Nonempty symbol → finite signed number object. Sum must equal 1 within 1e-12. Shorts allowed. No automatic normalization |
| confidence | Optional decimal strictly between 0 and 1. API default 0.95 for both routes. Use 0.95 for 95%. The native library also accepts percentages |

The server derives the private request from weight keys, dates and revision only. One portfolio return is the weighted sum of simple asset returns, rebalanced each retained period. Both success responses include revision, source, as_of_date, observations (number of returns) and dropped_dates (ascending date strings).

### Additional analysis fields

- `metrics` is an optional nonempty array of unique names from the table below. Default to all listed names. Return one entry per selected name and applicable scope. Identify entries by (name, scope), independently of order.
- `limits` is an optional object mapping selected portfolio risk metrics to finite nonnegative upper limits. Supported names are the VaR and CVaR measures, volatility, EWMA and GARCH volatility, max_drawdown and high_vol_probability. Cap probability and drawdown limits at 1. Default is no limits. Unknown or unselected limit keys fail validation.
- `config` is an optional object. Defaults are `lambda=0.94` (strictly between 0 and 1), `periods_per_year=252` (positive integer), `risk_free_rate=0` (finite per-period decimal), `paths=10000`, `horizon=1` (positive integers), `seed=42` (integer 0 through 9007199254740991) and `compound=false` (boolean). Optional `evt_threshold` is a finite decimal **loss** threshold. Omission leaves EVT unavailable. Do not invent Heston parameters. Heston is outside this first HTTP slice.

| Metric names | Scope and units |
| --- | --- |
| weight, risk_contribution | Per symbol. Signed weight and contribution to per-period volatility |
| gross_exposure, net_exposure | PORTFOLIO, weight units |
| volatility, ewma_volatility, garch_volatility | PORTFOLIO, sample or next-period volatility as a decimal |
| historical_var, historical_cvar, parametric_var, parametric_cvar, evt_var, evt_cvar | PORTFOLIO, per-period decimal loss units |
| monte_carlo_var, monte_carlo_cvar | PORTFOLIO, decimal loss over horizon. Add period returns unless compound is true |
| max_drawdown | PORTFOLIO, peak-to-trough decimal loss from initial wealth 1 |
| sharpe, sortino | PORTFOLIO, annualized ratios. Both use the configured risk-free rate as benchmark |
| low_vol_probability, high_vol_probability | PORTFOLIO, final filtered state probabilities in [0,1] |

**Response.** `returns` lists each retained date and decimal return in time order. Each metric has string name and scope. Available metrics have status `ok`, numeric value and empty note. Failed or undefined estimates have status `unavailable`, null value and a nonempty explanation. Keep HTTP 200 when other results can be returned. A genuine zero stays numeric. `alerts` contains only available values strictly above the configured limit, dated as of the result. Equality never alerts here. The separate Module 7 file workflow retains its inclusive regime threshold.

## 3. VaR backtests · application implements

**POST /api/v1/backtests**

**Backtest request**

```json
{
  "start": "2023-03-10",
  "end": "2023-03-15",
  "revision": "sample-v1",
  "weights": {
    "TECH": 0.6,
    "BANK": 0.4
  },
  "confidence": 0.95,
  "model": "historical",
  "window": 2
}
```

**Backtest response**

```json
{
  "revision": "sample-v1",
  "source": "synthetic",
  "as_of_date": "2023-03-15",
  "observations": 3,
  "dropped_dates": [
    "2023-03-13"
  ],
  "forecasts": [
    {
      "date": "2023-03-15",
      "value_at_risk": 0,
      "actual_return": -0.02628238850841573,
      "exceeded": true
    }
  ],
  "exceedances": 1,
  "kupiec": {
    "likelihood_ratio": 5.99146454710798,
    "reject_at_five_percent": true
  }
}
```

Use the shared fields in section 2 plus `window` (integer, default 250, at least 2 and less than observations) and `model` (default `historical`). Other supported values are `parametric`, `ewma`, `arch`, `garch` and `hmm`. For EWMA only, optional `lambda` defaults to 0.94 and must be in (0,1). For ARCH only, require `arch` with finite `omega > 0` and `0 ≤ alpha < 1` supplied from prior information. Reject incompatible options.

The response uses integer counts and numeric returns, forecasts and likelihood ratios. Both decision flags are booleans. The first window of returns is training data. For day t use only [t−window, t) for fits and variance seeds. For each later retained date return one forecast in order. The number of forecasts is observations minus window. Set `exceeded` to true only if `-actual_return > value_at_risk`. Equality is false. Count true flags as exceedances. Return the Kupiec likelihood ratio using tail probability 1−confidence and reject only above 3.841458820694124. A failed fit aborts the run with `MODEL_UNAVAILABLE`. Never silently skip a forecast.

The example’s two training returns are positive. The historical loss forecast is zero and the final loss exceeds it. This one-forecast example tests wiring only. A revision pins the data for replay. Proof of what was known on a historical date requires separate point-in-time data.

## 4. Shared failure contract

**Error response**

```json
{
  "error": {
    "code": "UNKNOWN_SYMBOL",
    "message": "No matching symbol",
    "field": "symbols",
    "retryable": false,
    "request_id": "fixture-001"
  }
}
```

Every failure has a stable string code, safe message, nullable field name, boolean retryable and opaque request_id for support. The application translates private errors to public field names, e.g. symbols → weights. Never expose internal URLs, tokens, database errors or stack traces.

| HTTP | Code | Action |
| --- | --- | --- |
| 400 | INVALID_JSON, INVALID_REQUEST | Correct syntax, fields, types or options |
| 401 / 403 | UNAUTHENTICATED / FORBIDDEN | Resolve access with the owning service |
| 404 | UNKNOWN_SYMBOL, UNKNOWN_REVISION | Correct the identifier or explicitly select another revision |
| 410 | REVISION_EXPIRED | Report that replay is unavailable |
| 413 | REQUEST_TOO_LARGE | Reduce window, symbol count or simulation workload |
| 422 | INCOMPATIBLE_SERIES, NO_PRIOR_PRICE, INSUFFICIENT_HISTORY, INVALID_WEIGHTS, MODEL_UNAVAILABLE | Change inputs or select another model |
| 429 | RATE_LIMITED | Honor Retry-After |
| 500 | INTERNAL_ERROR | Report the request ID |
| 502 | INVALID_PROVIDER_RESPONSE | Reject mismatched dates, keys, metadata or nonpositive prices |
| 503 / 504 | DATA_NOT_READY, PROVIDER_UNAVAILABLE / PROVIDER_TIMEOUT | Retry within the caller deadline or surface the failure |

Only 429, 503 and 504 are retryable. Use bounded retries with backoff and the same pinned revision. Without a pin, latest can change. Do not retry validation failures. For deployment use HTTPS and private service authentication. The browser never calls the internal route. Authentication mechanism, size limits and deadlines require agreement before release.

## 5. Joint acceptance checklist

| Exercise | Expected outcome |
| --- | --- |
| Replay the sample response with reversed key order | Same three returns and metrics, within 1e-12 for the deterministic example |
| Remove a key instead of returning null | Adapter rejects the payload with 502 |
| Make the last published BANK quote null | End date stays March 15, effective date moves to March 14, two returns remain |
| Request only TECH | March 13 is retained, four returns remain |
| Submit weights totaling 0.9 or confidence 95 | Validation fails before a provider call |
| Pin a revision and ingest a correction | Old revision replays unchanged or returns 410. New revision is distinct |
| Set a limit exactly to its metric, or a realized loss exactly to forecast VaR | No alert or exceedance respectively |
| Change only the final return | Forecast for that date remains unchanged, realized outcome may change |

### Run the examples offline

The seven JSON blocks in this file are the complete fixture set. With the repository checkout and Python 3, run the following from the root. No packages or network access are needed. Use a new output directory for each export.

```powershell
python docs/riskforge/check_contract.py
python docs/riskforge/check_contract.py --export build/riskforge-fixtures
```

The command checks the example arithmetic and the source CSV. It does not call an HTTP service. For a mock, accept `price-request.json` and return `price-response.json`. The client team can use the matching `analysis-*.json`, `backtest-*.json` and `error-response.json` files.

**Piyush’s first deliverable** — Return the price response above from a local adapter, then exercise the gap, missing-prior and unknown-symbol cases. A fixture response is enough for initial integration. Our team will supply the analytics client and tests.

**Please confirm before freezing v1**

1. Which canonical symbol convention, exchange calendar, time zone and quote currency should we support first?
2. Can the source supply split- and dividend-adjusted closes, a complete prior row and explicit missing sessions? How will it mark the end of published coverage?
3. How long can a revision be replayed, and can the source distinguish historical publication time from later corrections?
4. Is the proposed private HTTP boundary suitable, or should we exchange the same JSON as files first? Agree on maximum window size, symbols, timing, service authentication and redistribution rights before staging.
