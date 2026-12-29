# Quantitative Portfolio Risk Engine

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)
![CMake](https://img.shields.io/badge/CMake-3.16%2B-064F8C?logo=cmake)
![GoogleTest](https://img.shields.io/badge/tests-GoogleTest-4285F4)
![Status](https://img.shields.io/badge/status-in%20development-orange)

A modular C++17 engine for portfolio risk analytics, built from first principles. It takes historical prices through risk metrics, volatility forecasts, regime detection and reports.

> **Current stage:** Modules 1–7 are implemented, including portfolio risk reporting, alerts, and historical comparisons.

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

## Quick start

Requires a C++17 compiler, CMake 3.16+ and Git. The first configure downloads GoogleTest.

```bash
git clone https://github.com/itsokaypiyush/Quant-Risk-Engine-in-cpp-.git
cd Quant-Risk-Engine-in-cpp-
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run the demo from the repository root:

```bash
./build/qre_demo                    # Linux, macOS, MinGW
.\build\Release\qre_demo.exe        # Windows, Visual Studio
```

## Usage

```cpp
#include "qre/MarketData.hpp"
#include "qre/ReturnCalculator.hpp"
#include "qre/RiskMetrics.hpp"

using namespace std;

const auto data = qre::MarketData::fromFile("data/sample_prices.csv");
const auto returns = qre::ReturnCalculator::compute(
    data.prices("TECH"), qre::ReturnType::Simple);

// Module 4 assumes portfolio/simple-return observations.
const vector<double> simpleReturns{0.01, -0.02, 0.03, -0.01};
const double historicalLoss =
    qre::RiskMetrics::historicalVaR(simpleReturns, 0.95);
const double tailLoss =
    qre::RiskMetrics::cvar(simpleReturns, 0.95);
const double maxLoss =
    qre::RiskMetrics::maximumDrawdown(
        {100.0, 105.0, 95.0, 110.0});

const auto ewmaVariance =
    qre::VolatilityModels::ewmaVariance(simpleReturns, 0.94);
const qre::GarchParameters parameters{0.000002, 0.08, 0.90};
const auto varianceForecast =
    qre::VolatilityModels::garchForecast(simpleReturns, 5, parameters);
const qre::GarchFit fit =
    qre::VolatilityModels::fitGarch(simpleReturns);
```

Run the full workflow with Module 7:

```cpp
#include "qre/RiskEngine.hpp"

qre::RiskEngineConfig config;
config.dataFile = "data/sample_prices.csv";
config.reportFile = "risk-report.csv";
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
```

The configured date bounds are inclusive and apply to return observation dates;
the first return in a window uses the preceding available price as its base.
The engine writes its CSV report during `run()` and throws if the output file
cannot be opened or written. VaR and CVaR are positive **daily** losses;
volatility and risk contributions are reported daily or annualised as labeled,
returns include period total, daily mean, and annualised arithmetic mean, and
Sharpe/Sortino are annualised. Historical comparison requires both comparison
dates, requires that period to end before the current period, and uses the same
portfolio and settings. Optional daily VaR and drawdown limits generate breach
alerts; the turbulent-regime alert uses the filtered probability of the
higher-variance state in the fitted two-state HMM and its configurable
probability threshold.

Input format (use split- and dividend-adjusted prices):

```csv
date,INDEX,TECH,BANK
2025-01-01,1000.00,500.00,300.00
2025-01-02,1004.50,,301.20
```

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
- [x] Risk reports, configurable alerts, asset risk breakdown, and historical comparison

## Sample data

`data/sample_prices.csv` is **synthetic**, generated by `scripts/make_sample_data.py`. It is not real market data and should not be used for investment decisions.

## Author

**Piyush Mishra** · [GitHub](https://github.com/itsokaypiyush)
