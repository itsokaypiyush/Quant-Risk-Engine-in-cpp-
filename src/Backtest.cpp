#include "qre/Backtest.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "Confidence.hpp"
#include "qre/HiddenMarkovModel.hpp"
#include "qre/RiskMetrics.hpp"
#include "qre/Statistics.hpp"

namespace qre {
namespace {
using namespace std;

// Invert the loss CDF, including the next-state mixture for the HMM.
double gaussianVaR(double confidence, const array<double, 2>& means,
                   const array<double, 2>& variances, double weight0) {
    const double s0 = sqrt(variances[0]);
    const double s1 = sqrt(variances[1]);
    if (!isfinite(s0) || !isfinite(s1)) throw domain_error("invalid forecast variance");
    if (s0 == 0 && s1 == 0) return 0;
    const auto cdf = [](double x, double sigma) {
        if (sigma == 0) return x >= 0 ? 1.0 : 0.0;
        return 0.5 * erfc(-x / (sqrt(2.0) * sigma));
    };
    double lo = 0;
    double hi = max({0.0, -means[0] + 10 * s0, -means[1] + 10 * s1});
    for (int iteration = 0; iteration < 80; ++iteration) {
        const double mid = lo + (hi - lo) / 2;
        const double probability = weight0 * cdf(mid + means[0], s0) +
                                   (1 - weight0) * cdf(mid + means[1], s1);
        if (probability < confidence) lo = mid;
        else hi = mid;
    }
    return lo;
}

double forecast(const vector<double>& past, const BacktestConfig& c, double confidence) {
    const double seed = Statistics::variance(past);
    double variance = 0;
    switch (c.model) {
        case VaRModel::Historical:
            return RiskMetrics::historicalVaR(past, confidence);
        case VaRModel::Parametric:
            return RiskMetrics::parametricVaR(past, confidence);
        case VaRModel::Ewma:
            variance = VolatilityModels::ewmaForecast(past, 1, c.lambda, seed).front();
            break;
        case VaRModel::Arch:
            if (!c.arch) throw invalid_argument("ARCH requires parameters");
            variance = VolatilityModels::archForecast(past, 1, *c.arch, seed).front();
            break;
        case VaRModel::Garch: {
            const auto fit = VolatilityModels::fitGarch(past);
            if (!fit.converged) throw domain_error("rolling GARCH did not converge");
            variance = VolatilityModels::garchForecast(past, 1, fit.parameters, seed).front();
            break;
        }
        case VaRModel::Hmm: {
            const auto fit = HiddenMarkovModel::fit(past);
            if (!fit.converged) throw domain_error("rolling HMM did not converge");
            const auto& p = fit.parameters;
            const auto last = HiddenMarkovModel::filter(past, p).back();
            const double next = last[0] * p.transitionProbabilities[0][0] +
                                last[1] * p.transitionProbabilities[1][0];
            return gaussianVaR(confidence, p.means, p.variances, next);
        }
        default: throw invalid_argument("invalid forecast model");
    }
    return gaussianVaR(confidence, {0, 0}, {variance, variance}, 1);
}
}  // namespace

KupiecResult Backtest::kupiec(std::size_t forecasts, std::size_t exceedances,
                              double p) {
    if (!forecasts || exceedances > forecasts || !(p > 0 && p < 1)) {
        throw std::invalid_argument("invalid Kupiec counts or tail probability");
    }
    const double x = static_cast<double>(exceedances);
    const double hits = static_cast<double>(forecasts - exceedances);
    const double n = static_cast<double>(forecasts);
    double lr = 0;
    if (x > 0) lr += x * (std::log(x / n) - std::log(p));
    if (hits > 0) lr += hits * (std::log(hits / n) - std::log1p(-p));
    lr = std::max(0.0, 2 * lr);
    return {lr, lr > 3.841458820694124};
}

BacktestResult Backtest::run(const std::vector<double>& returns, const BacktestConfig& c) {
    if (c.window < 2 || c.window >= returns.size()) {
        throw std::invalid_argument("need at least two training returns and one forecast");
    }
    const double confidence = detail::normalizeConfidence(c.confidence);
    BacktestResult result{};
    for (std::size_t t = c.window; t < returns.size(); ++t) {
        const std::vector<double> past(returns.data() + t - c.window, returns.data() + t);
        const double var = forecast(past, c, confidence);
        if (!std::isfinite(returns[t]) || !std::isfinite(var)) {
            throw std::domain_error("non-finite observation or forecast");
        }
        const bool exceeded = -returns[t] > var;
        result.forecasts.push_back({t, var, returns[t], exceeded});
        if (exceeded) ++result.exceedances;
    }
    result.coverage = kupiec(result.forecasts.size(), result.exceedances, 1 - confidence);
    return result;
}

}  // namespace qre
