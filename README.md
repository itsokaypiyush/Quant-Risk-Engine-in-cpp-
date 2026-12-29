# Quantitative Portfolio Risk Engine

A C++17 library and command-line demo for computing portfolio risk from adjusted prices.
The included sample is **synthetic**. Its outputs illustrate the APIs and are unsuitable
for investment decisions.

For RiskForge, see the [dashboard](web/README.md), [SQLite handoff](docs/riskforge/STAGING.md),
[access controls](docs/riskforge/ACCESS.md) and [local release rehearsal](docs/riskforge/RELEASE.md).

## Architecture

```mermaid
flowchart LR
    CSV[(CSV prices)] --> MD[MarketData] --> RC[ReturnCalculator]
    RC --> ST[Statistics and Covariance]
    RC --> VM[VolatilityModels]
    ST --> PF[Portfolio]
    PF --> RM[RiskMetrics Service]
    RM --> RP[Reporting Layer]
    PF --> MC[Monte Carlo]
    MC --> RM
    VM --> RE[Risk Engine]
    VM --> SV[Stochastic Volatility]
    RC --> HMM[HMM Regimes]
    HMM --> RE
    RM --> EVT[Extreme Value Theory]
    RM --> RE
    RE --> OUT[(CSV reports)]
```

## Features

- CSV ingestion of date-aligned, multi-asset prices
- Strict validation of dates (including leap years), duplicates, column counts and non-positive or non-numeric prices
- Explicit missing-data policies: `DropRow` (default) or `ForwardFill`
- A load report counting rows read, rows dropped and values filled, with warnings
- Simple and logarithmic returns
- Sample mean, variance, volatility and annualised volatility
- Covariance and correlation matrices, and beta
- Portfolio expected return and variance
- Portfolio volatility, marginal risk, risk contributions and diversification ratio
- Gross and net exposure reporting for long and short positions
- Historical and parametric VaR with configurable confidence
- Historical and parametric CVaR reported as positive losses
- Maximum drawdown, Sharpe ratio, Sortino ratio and tracking error
- Rolling volatility, EWMA, ARCH(1), and GARCH(1,1)
- Multi-period conditional-variance forecasts and constrained GARCH fitting
- Seeded correlated Monte Carlo return paths with portfolio VaR and CVaR
- Generalized Pareto tail fitting for configurable-threshold EVT VaR and CVaR
- Two-state Gaussian HMM regime fitting with filtered state probabilities
- Seeded Heston stochastic-volatility paths using full truncation
- Configurable end-to-end risk engine with dated CSV reports, asset risk contributions, limit alerts, and historical-period comparison
- Rejection of invalid or mismatched inputs and zero denominators
- Unit tests checked against hand-calculated values

## Build, test and install

Use Git, CMake 3.16+ and a C++17 compiler. Configuration fetches GoogleTest v1.15.2
unless you pass `-DQRE_BUILD_TESTS=OFF`. From the repository root in PowerShell run

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
Push-Location build
ctest -C Release --output-on-failure
Pop-Location
cmake --install build --config Release --prefix build/install
```

The installation contains the library under `lib` and public headers under
`include/qre`. Link against `qre` and add the installed include directory.
The demo stays in the build tree. GitHub Actions targets MSVC and Ubuntu GCC.

## Run the demo

```powershell
$demo = if (Test-Path build/Release/qre_demo.exe) { "build/Release/qre_demo.exe" } else { "build/qre_demo.exe" }
& $demo --report build/period-report.csv --symbols "TECH,BANK" --weights "0.6,0.4"
& $demo --summary
& $demo --csv
& $demo data/sample_prices.csv TECH=0.6 BANK=0.4
```

With no arguments, the Module 7 demo writes `risk_report.csv` in the current
directory, replacing any existing file. It uses the synthetic sample and weights
TECH 40%, BANK 35% and ENERGY 25%. Use `--data` and `--report` for input and output
paths. The other named options are `--symbols`, `--weights`, `--confidence`,
`--max-var` and `--max-drawdown`. Supply a value after each option.

For in-memory analytics, start with `--summary`, `--csv` or a positional input path.
Without a path, this mode uses the synthetic file, weights INDEX 40%, TECH 30%,
BANK 20% and ENERGY 10%, and an illustrative EVT loss threshold of 1%.
Replace the path with your own **split- and dividend-adjusted** prices. A path
alone assigns equal weights to all columns. Supplying symbol weights selects just
those assets. Weights must sum to one and may include shorts. For custom files
set an explicit EVT threshold through the library to enable EVT. Put `--csv`
first to write only the report to standard output.

The first column must be `date` in YYYY-MM-DD format, followed by unique symbols.
Use positive prices and unquoted fields. A leading UTF-8 BOM is accepted.
Rows are sorted by date. Duplicate dates and corrupt values throw. Empty fields,
NA, NaN and null are missing. The default drops incomplete rows, so a return
may span a gap. The library also offers `MissingPolicy::ForwardFill`.

## Library example

The example sends CSV to standard output and diagnostics to standard error.
Its limits are examples chosen for the synthetic file.

```cpp
#include <iostream>
#include "qre/Backtest.hpp"
#include "qre/RiskReport.hpp"

int main() {
    const auto data = qre::MarketData::fromFile("data/sample_prices.csv");
    const qre::Portfolio portfolio({"TECH", "BANK"}, {0.6, 0.4});
    qre::RiskConfig config;
    config.evtThreshold = 0.01;
    const auto result = qre::RiskEngine::run(data, portfolio, config);
    qre::RiskReport::writeCsv(std::cout, result);
    for (const auto& alert : qre::RiskReport::evaluateAlerts(
             result, {{"historical_var", 0.02}, {"high_vol_probability", 0.8}})) {
        std::cerr << alert.date.toString() << " " << alert.metric
                  << " above " << alert.limit << '\n';
    }
    qre::BacktestConfig rolling;
    rolling.window = 250;
    rolling.confidence = config.confidence;
    const auto test = qre::Backtest::run(result.portfolioReturns, rolling);
    std::cerr << test.exceedances << " exceptions in " << test.forecasts.size()
              << " forecasts, LR = " << test.coverage.likelihoodRatio << '\n';
}
```

## Module 7 file reports and historical comparisons

Use `RiskEngine(config).run()` for a date-filtered, section-based file report.
The in-memory example above uses `RiskEngine::run(data, portfolio, config)` and
a separate metric CSV format. The file example overwrites its output path.

```cpp
#include "qre/RiskEngine.hpp"

int main() {
    qre::RiskEngineConfig config;
    config.dataFile = "data/sample_prices.csv";
    config.reportFile = "build/module7-report.csv";
    config.symbols = {"TECH", "BANK"};
    config.weights = {0.6, 0.4};
    config.confidence = 0.95;
    config.alertLimits.maximumDailyVaR = 0.03;
    config.alertLimits.maximumDrawdown = 0.20;
    config.startDate = qre::Date::parse("2025-01-01");
    config.endDate = qre::Date::parse("2025-06-30");
    config.comparisonStartDate = qre::Date::parse("2024-07-01");
    config.comparisonEndDate = qre::Date::parse("2024-12-31");

    const qre::RiskReport report = qre::RiskEngine(config).run();
    return report.historicalComparison ? 0 : 1;
}
```

The configured date bounds are inclusive and apply to return observation dates. The first return in a window uses the preceding available price as its base.
The engine writes its CSV report during `run()` and throws if the output file
cannot be opened or written. VaR and CVaR are positive **daily** losses. Volatility and risk contributions are reported daily or annualised as labeled. Returns include period total, daily mean, and annualised arithmetic mean, and
Sharpe/Sortino are annualised. Historical comparison requires both comparison
dates, requires that period to end before the current period, and uses the same
portfolio and settings. Optional daily VaR and drawdown limits generate breach
alerts. The turbulent-regime alert uses the filtered probability of the
higher-variance state in the fitted two-state HMM and its configurable
probability threshold. The regime alert triggers at or above the limit.
File reports use `targetReturn` for Sortino. The in-memory API uses the risk-free
rate for Sortino and checks all limits with strict `>` via `RiskReport::evaluateAlerts`.

## In-memory results and assumptions

- The engine looks up prices by symbol and rebalances to constant weights every
  period. Portfolio returns use simple returns. Drawdown starts at wealth 1.
  Volatility and risk contributions are per period. Sharpe and Sortino use the
  per-period risk-free rate as benchmark and annualize using periodsPerYear.
- `RiskResult::at(name, scope)` returns a metric with an optional value and a
  note. Missing data, undefined ratios and failed fits produce unavailable
  metrics with reasons. Unknown portfolio symbols and invalid configuration throw.
- CSV columns are `as_of_date,metric,scope,value,status,note`. The date is the
  last usable observation. Scope is PORTFOLIO or a symbol. Unavailable rows
  have an empty value. Alerts use exact portfolio metric names such as
  `historical_cvar`, `volatility` and `max_drawdown`. Only available values
  strictly above a configured limit trigger an alert.
- Historical and parametric risk use one-period returns. Parametric risk and
  correlated Monte Carlo assume normal returns. Defaults are 95% confidence,
  10,000 paths, one period and seed 42. Monte Carlo sums returns by default.
  Set `RiskConfig::compound` to multiply rebalanced growth factors. The engine
  skips path storage. Direct callers of `MonteCarlo::simulate` retain paths by
  default and may pass `storePaths=false` followed by the compounding flag.
- EWMA and GARCH report next-period volatility. Fitted HMM states are ordered
  by increasing variance. Filtering preserves caller-supplied labels. The
  reported probabilities refer to the last observation.
- EVT fits losses equal to negated returns. Set `evtThreshold` in decimal loss
  units. The optimizer flags fits within 1e-7 of either shape bound as
  unconverged. Confidence accepts fractions or percentages such as 0.95 or 95.
- Heston results are omitted unless you supply `HestonConfig` with parameters
  and a time step. These separate portfolio scenarios compound simulated simple
  returns over the horizon. The engine does not calibrate Heston.

## Rolling backtests

`Backtest::run` consumes chronological portfolio returns. The default model is
historical VaR with 250 prior observations and 99% confidence. Each forecast
at index t uses only [t-window, t). The other choices are parametric VaR,
zero-mean Gaussian EWMA, ARCH and GARCH, and a predictive two-state Gaussian
HMM mixture. Supply ARCH parameters estimated before the evaluation period.
Variance seeds come from each training window. GARCH and HMM refit in each
window. A failed fit raises an exception to prevent silently dropping forecasts.

An exception means the realized loss strictly exceeds forecast VaR. Kupiec
coverage uses the likelihood ratio with zero-count terms omitted and rejects
at 5% when LR exceeds 3.841458820694124. This checks the exception frequency,
without testing serial independence.

## The mathematics

| Return | Definition | Used for |
|---|---|---|
| Simple | $r_t = P_t / P_{t-1} - 1$ | Aggregating across assets |
| Log | $\ell_t = \ln(P_t / P_{t-1})$ | Aggregating across time |

| Statistic | Definition |
|---|---|
| Sample variance | $s^2 = \frac{1}{n-1}\sum (r_t - \bar{r})^2$ |
| Annualised volatility | $s\sqrt{252}$ for daily returns |
| Covariance | $s_{xy} = \frac{1}{n-1}\sum (x_t - \bar{x})(y_t - \bar{y})$ |
| Correlation | $\rho_{xy} = s_{xy} / (s_x s_y)$ |
| Beta | $\beta = s_{am} / s_m^2$ (asset $a$, market $m$) |

| Risk metric | Definition |
|---|---|
| Historical VaR | Positive loss of the `(1 - confidence)` empirical percentile |
| Parametric VaR | $\max(0,\,-(\mu-z_\alpha\sigma))$ |
| CVaR | Average positive loss beyond the VaR tail |
| Maximum drawdown | $\max_t (peak_t-price_t)/peak_t$ |
| Sharpe ratio | $(\bar r-r_f)/s_r\times\sqrt{252}$ |
| Sortino ratio | $(\bar r-r_t)/DD_t\times\sqrt{252}$ |
| Tracking error | Annualised volatility of portfolio returns minus benchmark returns |

| Volatility model | Conditional variance |
|---|---|
| Rolling | Sample variance of the latest N returns |
| EWMA | $\sigma_t^2 = \lambda\sigma_{t-1}^2 + (1-\lambda)r_{t-1}^2$ |
| ARCH(1) | $\sigma_t^2 = \omega + \alpha r_{t-1}^2$ |
| GARCH(1,1) | $\sigma_t^2 = \omega + \alpha r_{t-1}^2 + \beta\sigma_{t-1}^2$ |

The recursive models assume daily simple returns with a mean near zero.
EWMA defaults to $\lambda=0.94$. The first filtered variance is initialized
from the full-sample variance unless an explicit seed is supplied; for
online filtering, supply an initial variance based only on available history.
GARCH requires $\omega>0$, $\alpha,\beta\geq0$, and $\alpha+\beta<1$; its
long-run variance is $\omega/(1-\alpha-\beta)$. Multi-step forecasts use
expected future squared returns and therefore decay toward that long-run level.
GARCH fitting uses Gaussian quasi-maximum likelihood and a constrained,
multi-start Nelder-Mead search without adding an optimizer dependency.

Monte Carlo uses a Cholesky factor of the supplied covariance matrix to
generate correlated multivariate-normal one-period returns. Portfolio outcomes
are the weighted arithmetic sum over each simulated horizon; VaR and CVaR are
reported as positive losses. A fixed seed reproduces paths, and the covariance
input must be symmetric and positive semidefinite.

Extreme Value Theory fits a Generalized Pareto distribution to losses strictly
above a caller-supplied threshold. The default minimum of 20 exceedances guards
against fitting an unusably small tail sample; confidence quantiles must lie
beyond that threshold. EVT CVaR is finite only when the fitted shape is below 1.

The two-state Gaussian HMM uses scaled forward-backward recursions and
multi-start Baum-Welch fitting. `HiddenMarkovModel::filter` returns filtered
state probabilities using observations only through each time step; use these
probabilities rather than smoothed probabilities in historical tests.

Heston simulation uses correlated return/variance shocks and the full
truncation Euler scheme: negative variance states are retained internally for
the variance update but truncated to zero for drift, diffusion, and reported
conditional variance. The supplied time step controls the model's time units.

## Design decisions

- **Column-wise price storage** keeps each asset's history contiguous.
- **Corrupt data throws** an exception instead of being silently repaired.
- **Rows with gaps are dropped by default**, because forward filling adds artificial zero returns. The trade-off is that the next return spans more than one day.
- **Analytics are layered:** return generation is separate from stateless risk and volatility services; model parameters and forecast outputs are explicit values.

Loading R rows of A assets takes O(RA + R log R) time and O(RA) space. Return calculation is O(n).

## Project structure

```
include/qre/   public headers
src/           implementations
tests/         unit tests
apps/          demo executable
data/          sample prices
scripts/       sample data generator
```

## Roadmap

- [x] Market data ingestion and returns
- [x] Statistics, covariance, correlation, beta
- [x] Portfolio analytics and risk contribution
- [x] VaR, CVaR, drawdown, Sharpe, Sortino and tracking error
- [x] Rolling, EWMA, ARCH and GARCH(1,1) volatility
- [x] Monte Carlo, stochastic volatility, HMM regimes, Extreme Value Theory
- [x] Portfolio risk engine, CSV reports, asset risk breakdown, alerts and historical comparisons
- [x] Rolling VaR backtests and Kupiec coverage
- [x] Library and header installation

## Sample data

`data/sample_prices.csv` is **synthetic**, generated by `scripts/make_sample_data.py`. It is not real market data and should not be used for investment decisions.

## Author

**Piyush Mishra** · [GitHub](https://github.com/itsokaypiyush)
