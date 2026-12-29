#include "qre/RiskEngine.hpp"

#include <cmath>
#include <cstddef>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "Confidence.hpp"
#include "qre/CovarianceCalculator.hpp"
#include "qre/ExtremeValueTheory.hpp"
#include "qre/HiddenMarkovModel.hpp"
#include "qre/MonteCarlo.hpp"
#include "qre/ReturnCalculator.hpp"
#include "qre/RiskMetrics.hpp"
#include "qre/Statistics.hpp"
#include "qre/VolatilityModels.hpp"

namespace qre {
using namespace std;

const Metric& RiskResult::at(const string& name, const string& scope) const {
    for (const auto& metric : metrics) {
        if (metric.name == name && metric.scope == scope) return metric;
    }
    throw out_of_range("unknown metric: " + name + " for " + scope);
}

RiskResult RiskEngine::run(const MarketData& data, const Portfolio& p,
                           const RiskConfig& c) {
    const double confidence = detail::normalizeConfidence(c.confidence);
    if (!c.paths || !c.horizon || !c.periodsPerYear || !isfinite(c.riskFreeRate) ||
        !(c.lambda > 0 && c.lambda < 1) ||
        (c.evtThreshold && !isfinite(*c.evtThreshold))) {
        throw invalid_argument("invalid risk configuration");
    }
    RiskResult out{data.dates().back(), vector<double>(data.size() - 1), {}};
    auto& r = out.portfolioReturns;
    vector<vector<double>> series;
    vector<double> means;
    for (size_t i = 0; i < p.size(); ++i) {
        const auto& prices = data.prices(p.symbols()[i]);
        series.push_back(ReturnCalculator::compute(prices, ReturnType::Simple));
        means.push_back(Statistics::mean(series.back()));
        for (size_t t = 0; t < r.size(); ++t) {
            r[t] += p.weights()[i] * series.back()[t];
        }
        out.metrics.push_back({"weight", p.symbols()[i], p.weights()[i], {}});
    }

    // Keep failures local to the metrics that depend on the failed model.
    const auto add = [&](const string& name, auto calculate,
                         const string& scope = "PORTFOLIO") {
        Metric m{name, scope, nullopt, {}};
        try {
            const double value = calculate();
            if (!isfinite(value)) throw overflow_error("non-finite result");
            m.value = value;
        } catch (const logic_error& e) {
            m.note = e.what();
        } catch (const runtime_error& e) {
            m.note = e.what();
        }
        out.metrics.push_back(m);
    };
    const auto pairMetrics = [&](const string& first, const string& second, auto model) {
        try {
            const auto values = model();
            add(first, [&] { return values[0]; });
            add(second, [&] { return values[1]; });
        } catch (const exception& e) {
            for (const auto& name : {first, second}) {
                out.metrics.push_back({name, "PORTFOLIO", nullopt, e.what()});
            }
        }
    };

    add("gross_exposure", [&] { return p.grossExposure(); });
    add("net_exposure", [&] { return p.netExposure(); });
    add("volatility", [&] { return Statistics::volatility(r); });
    add("historical_var", [&] { return RiskMetrics::historicalVaR(r, confidence); });
    add("historical_cvar", [&] { return RiskMetrics::historicalCVaR(r, confidence); });
    add("parametric_var", [&] { return RiskMetrics::parametricVaR(r, confidence); });
    add("parametric_cvar", [&] { return RiskMetrics::parametricCVaR(r, confidence); });
    add("max_drawdown", [&] {
        vector<double> wealth{1};
        for (double x : r) wealth.push_back(wealth.back() * (1 + x));
        return RiskMetrics::maximumDrawdown(wealth);
    });
    add("sharpe", [&] { return RiskMetrics::sharpeRatio(r, c.riskFreeRate, c.periodsPerYear); });
    add("sortino", [&] { return RiskMetrics::sortinoRatio(r, c.riskFreeRate, c.periodsPerYear); });
    add("ewma_volatility", [&] {
        return sqrt(VolatilityModels::ewmaForecast(r, 1, c.lambda).front());
    });
    add("garch_volatility", [&] {
        const auto fit = VolatilityModels::fitGarch(r);
        if (!fit.converged) throw domain_error("GARCH did not converge");
        return sqrt(VolatilityModels::garchForecast(r, 1, fit.parameters).front());
    });
    pairMetrics("low_vol_probability", "high_vol_probability", [&] {
        const auto fit = HiddenMarkovModel::fit(r);
        if (!fit.converged) throw domain_error("HMM did not converge");
        return HiddenMarkovModel::filter(r, fit.parameters).back();
    });

    vector<vector<double>> covariance;
    vector<double> contributions;
    string reason;
    try {
        covariance = CovarianceCalculator::covarianceMatrix(series);
        contributions = p.riskContributions(covariance);
    } catch (const exception& e) {
        reason = e.what();
    }
    for (size_t i = 0; i < p.size(); ++i) {
        add("risk_contribution", [&] {
            if (contributions.empty()) throw domain_error(reason);
            return contributions[i];
        }, p.symbols()[i]);
    }
    pairMetrics("monte_carlo_var", "monte_carlo_cvar", [&] {
        if (covariance.empty()) throw domain_error(reason);
        const auto mc = MonteCarlo::simulate(means, covariance, p.weights(),
            c.paths, c.horizon, c.seed, confidence, false, c.compound);
        return vector<double>{mc.valueAtRisk, mc.conditionalValueAtRisk};
    });

    optional<GeneralizedParetoFit> tail;
    add("evt_var", [&] {
        if (!c.evtThreshold) throw domain_error("no EVT loss threshold supplied");
        vector<double> losses;
        for (double x : r) losses.push_back(-x);
        tail = ExtremeValueTheory::fit(losses, *c.evtThreshold);
        if (!tail->converged) throw domain_error("EVT did not converge or shape at bound");
        return ExtremeValueTheory::valueAtRisk(*tail, confidence);
    });
    add("evt_cvar", [&] {
        if (!tail || !tail->converged) throw domain_error(out.at("evt_var").note);
        return ExtremeValueTheory::conditionalValueAtRisk(*tail, confidence);
    });
    if (c.heston) {
        pairMetrics("heston_var", "heston_cvar", [&] {
            const auto simulation = StochasticVolatility::simulateHeston(
                c.heston->parameters, c.paths, c.horizon, c.heston->timeStep, c.seed);
            vector<double> outcomes;
            for (const auto& path : simulation.returns) {
                double wealth = 1;
                for (double x : path) wealth *= 1 + x;
                outcomes.push_back(wealth - 1);
            }
            return vector<double>{RiskMetrics::historicalVaR(outcomes, confidence),
                                  RiskMetrics::historicalCVaR(outcomes, confidence)};
        });
    }
    return out;
}

}  // namespace qre
