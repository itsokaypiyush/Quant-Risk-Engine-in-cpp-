# Portfolio risk engine review guide

This PR combines all six phases on `hardening/phase-6`. It includes the Phase 1
commits, so the maintainer can review and merge this branch directly into
`main`. No separate Phase 1 merge is needed.

## Module 7 integration

The branch incorporates `bef015e` from main. The [file workflow](src/PeriodReport.cpp)
keeps `RiskEngine(config).run()`, interval comparisons, asset breakdowns and
the section-based CSV. The [in-memory workflow](src/RiskEngine.cpp) keeps
`RiskEngine::run(data, portfolio, config)` and the metric CSV.

Module 7's `report.alerts` field and the original PR's static helper shared a
name. Use `RiskReport::evaluateAlerts(result, limits)` for the in-memory API.
All in-memory limits remain strict. Module 7 retains its inclusive regime limit.

The CLI integration also includes `547f2d8`. Running without arguments retains
Module 7's default file report. Use `--summary` for the in-memory sample,
`--csv` for metric CSV output or a positional CSV path for custom analysis.

Both original test suites run together. A new cross-check verifies matching
full-period results and the two distinct output formats. See the latest PR
checks for the integrated build.

## What changed

| Phase | Main changes | Review entry points |
| --- | --- | --- |
| 1 | Replaced compiler-specific includes, removed public namespace imports, fixed historical CVaR tail counts and accepted UTF-8 BOM headers. Added Windows and Linux CI. | [Risk metrics](src/RiskMetrics.cpp), [CSV reader](src/MarketData.cpp), [CI](.github/workflows/ci.yml) |
| 2 | Ordered fitted HMM states by variance, reported EVT convergence, unified confidence formats and added optional Monte Carlo path storage and compounding. | [HMM](src/HiddenMarkovModel.cpp), [EVT](src/ExtremeValueTheory.cpp), [simulation](src/MonteCarlo.cpp) |
| 3 | Connected symbol-based weights, simple returns, exposures, contributions, volatility, loss metrics, ratios and regime probabilities. Unavailable metrics include reasons. | [Engine API](include/qre/RiskEngine.hpp), [implementation](src/RiskEngine.cpp) |
| 4 | Added dated CSV reports and strict upper-limit alerts. Missing values and values equal to a limit do not trigger alerts. | [Reports](src/RiskReport.cpp), [boundary tests](tests/test_risk_report.cpp) |
| 5 | Added rolling VaR forecasts for six models and Kupiec coverage testing. Each forecast excludes the current and future returns. | [Backtests](src/Backtest.cpp), [regression tests](tests/test_backtest.cpp) |
| 6 | Added installation rules, custom CSV inputs, named weights and CSV output. Fixed the MSVC GARCH build and large-offset variance precision. | [Build](CMakeLists.txt), [demo](apps/main.cpp), [statistics](src/Statistics.cpp), [usage](README.md) |

## Compatibility and assumptions

- Rebuild clients against the updated headers. Callers that relied on implicit standard names need explicit `std::` qualification. The GPD fit has two new trailing fields.
- The engine rebalances to constant weights each period. A custom CSV without explicit weights uses equal weights. Prices must be split- and dividend-adjusted. Quoted input fields are unsupported.
- Parametric and Monte Carlo estimates assume normally distributed returns. Direct simulation retains paths and adds period returns by default. Compounding is opt-in.
- EVT needs an explicit threshold on **losses**. A fitted shape within 1e-7 of a bound counts as unconverged. Heston requires caller-supplied parameters and a time step.
- Rolling GARCH and HMM refit on each training window. Failed fits stop the backtest. The Kupiec test checks exceedance frequency only.

## Verification and review

[GitHub Actions for the implementation commit](https://github.com/itsokaypiyush/Quant-Risk-Engine-in-cpp-/actions/runs/52507454993)
passed all 56 tests on both Windows MSVC and Ubuntu GCC. Local MinGW Release
also passed all 56 tests. The installed headers compiled independently, and the
README example linked against the installed library.

From the repository root, reproduce the build and test run with PowerShell.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
Push-Location build
ctest -C Release --output-on-failure
Pop-Location
```

Before merging, check the latest PR jobs and review the symbol-order,
missing-metric, alert-boundary and no-look-ahead tests. The bundled prices
are synthetic. Real-market validation remains outside this change.
