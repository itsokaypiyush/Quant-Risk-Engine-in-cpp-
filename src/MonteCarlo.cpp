#include "qre/MonteCarlo.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "qre/RiskMetrics.hpp"

using namespace std;

namespace qre {
namespace {

vector<vector<double>> choleskyFactor(
    const vector<vector<double>>& covariance,
    size_t dimension) {
    if (covariance.size() != dimension) {
        throw invalid_argument("covariance dimensions must match mean returns");
    }

    double scale = 0.0;
    for (size_t row = 0; row < dimension; ++row) {
        if (covariance[row].size() != dimension) {
            throw invalid_argument("covariance matrix must be square");
        }
        if (scale == 0.0) {
            scale = 1.0;
        }
        for (size_t column = 0; column < dimension; ++column) {
            const double value = covariance[row][column];
            if (!isfinite(value)) {
                throw invalid_argument("covariance entries must be finite");
            }
            scale = max(scale, abs(value));
        }
    }
    const double symmetryTolerance = 1e-12 * scale;
    const double positiveTolerance = 1e-14 * scale;

    vector<vector<double>> lower(dimension, vector<double>(dimension, 0.0));
    for (size_t row = 0; row < dimension; ++row) {
        for (size_t column = 0; column <= row; ++column) {
            if (abs(covariance[row][column] - covariance[column][row]) >
                symmetryTolerance) {
                throw invalid_argument("covariance matrix must be symmetric");
            }
            long double residual =
                (static_cast<long double>(covariance[row][column]) +
                 static_cast<long double>(covariance[column][row])) /
                2.0L;
            for (size_t previous = 0; previous < column; ++previous) {
                residual -= static_cast<long double>(lower[row][previous]) *
                            static_cast<long double>(lower[column][previous]);
            }

            if (row == column) {
                if (residual < -static_cast<long double>(positiveTolerance)) {
                    throw invalid_argument(
                        "covariance matrix must be positive semidefinite");
                }
                lower[row][column] =
                    residual <= static_cast<long double>(positiveTolerance)
                        ? 0.0
                        : sqrt(static_cast<double>(residual));
            } else if (lower[column][column] > 0.0) {
                lower[row][column] =
                    static_cast<double>(residual) / lower[column][column];
            } else if (abs(residual) >
                       static_cast<long double>(symmetryTolerance)) {
                throw invalid_argument(
                    "covariance matrix must be positive semidefinite");
            }
        }
    }
    return lower;
}

}  // namespace

MonteCarloResult MonteCarlo::simulate(
    const vector<double>& meanReturns,
    const vector<vector<double>>& covariance,
    const vector<double>& weights,
    size_t pathCount,
    size_t horizon,
    uint64_t seed,
    double confidence,
    bool storePaths,
    bool compound) {
    if (meanReturns.empty() || weights.size() != meanReturns.size()) {
        throw invalid_argument(
            "mean returns and weights must have matching non-empty dimensions");
    }
    for (double value : meanReturns) {
        if (!isfinite(value)) {
            throw invalid_argument("mean returns must be finite");
        }
    }
    for (double value : weights) {
        if (!isfinite(value)) {
            throw invalid_argument("portfolio weights must be finite");
        }
    }
    if (pathCount == 0 || horizon == 0) {
        throw invalid_argument("path count and horizon must be positive");
    }

    const vector<vector<double>> lower =
        choleskyFactor(covariance, meanReturns.size());
    mt19937_64 generator(seed);
    normal_distribution<double> standardNormal(0.0, 1.0);

    MonteCarloResult result;
    if (storePaths) result.paths.resize(pathCount);
    result.portfolioReturns.reserve(pathCount);
    vector<double> independentShocks(meanReturns.size());
    vector<double> correlatedShocks(meanReturns.size());

    for (size_t path = 0; path < pathCount; ++path) {
        if (storePaths) result.paths[path].reserve(horizon);
        long double portfolioReturn = compound ? 1.0L : 0.0L;
        for (size_t step = 0; step < horizon; ++step) {
            for (double& shock : independentShocks) {
                shock = standardNormal(generator);
            }
            long double periodReturn = 0.0L;
            vector<double> assetReturns;
            if (storePaths) assetReturns.resize(meanReturns.size());
            for (size_t asset = 0; asset < meanReturns.size(); ++asset) {
                long double correlated = 0.0L;
                for (size_t source = 0; source <= asset; ++source) {
                    correlated +=
                        static_cast<long double>(lower[asset][source]) *
                        static_cast<long double>(independentShocks[source]);
                }
                correlatedShocks[asset] = static_cast<double>(correlated);
                const double value = meanReturns[asset] + correlatedShocks[asset];
                if (storePaths) assetReturns[asset] = value;
                if (!isfinite(value)) {
                    throw overflow_error("simulated return overflow");
                }
                (compound ? periodReturn : portfolioReturn) +=
                    static_cast<long double>(weights[asset]) *
                    static_cast<long double>(value);
            }
            if (compound) portfolioReturn *= 1.0L + periodReturn;
            if (storePaths) result.paths[path].push_back(move(assetReturns));
        }
        if (compound) portfolioReturn -= 1.0L;
        const double outcome = static_cast<double>(portfolioReturn);
        if (!isfinite(outcome)) {
            throw overflow_error("simulated portfolio return overflow");
        }
        result.portfolioReturns.push_back(outcome);
    }

    result.valueAtRisk =
        RiskMetrics::historicalVaR(result.portfolioReturns, confidence);
    result.conditionalValueAtRisk =
        RiskMetrics::historicalCVaR(result.portfolioReturns, confidence);
    return result;
}

}  // namespace qre
