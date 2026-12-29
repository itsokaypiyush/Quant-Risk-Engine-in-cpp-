# RiskForge API · Phase 8 local preview

This optional C++17 service defaults to **synthetic data**. It implements the two
application routes in the [Phase 7 proposal](../docs/riskforge/API_CONTRACTS.md).
For opt-in local SQLite integration see [Phase 12 staging](../docs/riskforge/STAGING.md).
Market data verification is pending. Keep this preview on loopback.
See [local access controls](../docs/riskforge/ACCESS.md) for protected staging.

## Quick start with Docker

Run from the repository root in PowerShell with Docker Desktop running Linux containers.

```powershell
docker build -f api/Dockerfile -t riskforge-api:phase8 .
docker run --rm --read-only -p 127.0.0.1:8080:8080 riskforge-api:phase8
```

The image runs as a non-root user. Its entry point uses `--container` to listen
on all interfaces inside the container. Keep the published port confined to
localhost. Stop with Ctrl+C. No image registry publication is needed.

## Exercise the service

From a second PowerShell terminal at the repository root, use a fresh directory
for the generated examples.

```powershell
$base = "http://127.0.0.1:8080"
Invoke-RestMethod "$base/healthz"
$fixtures = "build/demo-$([guid]::NewGuid())"
python docs/riskforge/check_contract.py --export $fixtures
Invoke-RestMethod "$base/api/v1/analyses" -Method Post -ContentType "application/json" -InFile "$fixtures/analysis-request.json" | ConvertTo-Json -Depth 8
Invoke-RestMethod "$base/api/v1/backtests" -Method Post -ContentType "application/json" -InFile "$fixtures/backtest-request.json" | ConvertTo-Json -Depth 8
python -B api/tests/test_http.py 8080
```

The sample has four symbols (INDEX, TECH, BANK and ENERGY) and weekday prices from
2023-01-02 through 2025-11-24. Use a start date after the first price to leave a
prior close. The example drops March 13, 2023 because BANK has no quote. Expect
three returns, one alert, an unavailable EVT estimate and one backtest forecast.
These observations illustrate the API only.

## Native build

Use CMake 3.16+, a C++17 compiler, Git and Python 3 for tests. The option defaults
to OFF. Enabling it downloads pinned single headers for cpp-httplib 0.73.0 and
nlohmann/json 3.12.0 with SHA-256 verification. No system install is required.
Windows builds target Windows 10 or newer. Keep the compiler runtime on PATH.

```powershell
cmake -S . -B build -DRISKFORGE_BUILD_API=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
$api = if (Test-Path build/api/Release/riskforge_api.exe) { "build/api/Release/riskforge_api.exe" } else { "build/api/riskforge_api.exe" }
& $api
```

Run from the repository root so the executable can read the checked-in sample.
Linux single-configuration builds use `./build/api/riskforge_api`. CTest uses
an ephemeral localhost port and shuts down its test process afterward.

## Boundaries and operating limits

- The provider receives dates, symbols and an optional revision. It never receives
  allocations. The immutable fixture ID is `sample-v1`. The checked-in file
  defines the sample calendar. Do not replace it with market data.
- The adapter validates price keys, dates, prior values and metadata. It feeds
  the retained rows to qre. Selection filters response metrics. The in-memory
  engine still computes its normal model set. Rolling backtests use the engine's
  forecast implementations and do not run full-history risk fits.
- Local budgets are provisional. Each request allows 64 KiB, JSON depth 12,
  20 symbols of up to 128 characters and 1,000 history rows. Paths are capped at
  100,000, horizon at 252 and paths × horizon × assets² at 5 million.
  Annualization accepts up to 1 million periods. Rolling GARCH and HMM allow
  window × forecast count up to 5,000. Over-budget requests receive 413.
- Two workers, a bounded queue and socket timeouts limit local usage. There is no
  hard cancellation of a running model. The default synthetic preview allows
  anonymous use. There is no TLS, durable request tracing or hosted deployment.
  Request IDs are process-local.
- Before remote staging, confirm Piyush's contract, add a separate authenticated provider
  implementation, validate its exchange sessions, enforce execution deadlines
  and test operational limits. Never fall back to synthetic prices on a live error.
