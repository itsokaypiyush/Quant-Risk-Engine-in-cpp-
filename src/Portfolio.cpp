#include "qre/Portfolio.hpp"

#include <cmath>
#include <cstddef>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace qre {

namespace {

constexpr double kWeightTolerance = 1e-12;

bool nearlyZero(double value) {
    return abs(value) <= kWeightTolerance;
}

} // namespace

Portfolio::Portfolio(const vector<string>& symbols,
                     const vector<double>& weights)
    : symbols_(symbols), weights_(weights) {
    if (symbols_.empty()) {
        throw invalid_argument("portfolio must contain at least one asset");
    }
    if (symbols_.size() != weights_.size()) {
        throw invalid_argument("symbols and weights must have matching lengths");
    }

    set<string> uniqueSymbols;
    double weightSum = 0.0;
    for (size_t i = 0; i < symbols_.size(); ++i) {
        if (symbols_[i].empty()) {
            throw invalid_argument("portfolio symbols must be non-empty");
        }
        if (!uniqueSymbols.insert(symbols_[i]).second) {
            throw invalid_argument("duplicate portfolio symbol: " + symbols_[i]);
        }
        if (!isfinite(weights_[i])) {
            throw invalid_argument("weights must be finite");
        }
        weightSum += weights_[i];
    }

    if (abs(weightSum - 1.0) > kWeightTolerance) {
        throw invalid_argument("portfolio weights must sum to 1");
    }
}

double Portfolio::grossExposure() const noexcept {
    double exposure = 0.0;
    for (double weight : weights_) {
        exposure += abs(weight);
    }
    return exposure;
}

double Portfolio::netExposure() const noexcept {
    double exposure = 0.0;
    for (double weight : weights_) {
        exposure += weight;
    }
    return exposure;
}

void Portfolio::validateMeanReturns(const vector<double>& meanReturns,
                                    size_t portfolioSize) {
    if (meanReturns.size() != portfolioSize) {
        throw invalid_argument("mean returns must match the portfolio size");
    }
    for (double meanReturn : meanReturns) {
        if (!isfinite(meanReturn)) {
            throw invalid_argument("mean returns must be finite");
        }
    }
}

void Portfolio::validateCovariance(const vector<vector<double>>& covariance,
                                   size_t portfolioSize) {
    if (covariance.size() != portfolioSize) {
        throw invalid_argument("covariance matrix must match the portfolio size");
    }
    for (const vector<double>& row : covariance) {
        if (row.size() != portfolioSize) {
            throw invalid_argument("covariance matrix must be square");
        }
        for (double value : row) {
            if (!isfinite(value)) {
                throw invalid_argument("covariance values must be finite");
            }
        }
    }
    for (size_t row = 0; row < portfolioSize; ++row) {
        for (size_t column = 0; column < portfolioSize; ++column) {
            if (abs(covariance[row][column] -
                    covariance[column][row]) > kWeightTolerance) {
                throw invalid_argument("covariance matrix must be symmetric");
            }
        }
    }
}

double Portfolio::expectedReturn(const vector<double>& meanReturns) const {
    validateMeanReturns(meanReturns, size());

    long double result = 0.0L;
    for (size_t i = 0; i < size(); ++i) {
        result += static_cast<long double>(weights_[i]) *
                  static_cast<long double>(meanReturns[i]);
    }
    return static_cast<double>(result);
}

double Portfolio::variance(const vector<vector<double>>& covariance) const {
    validateCovariance(covariance, size());

    long double result = 0.0L;
    for (size_t i = 0; i < size(); ++i) {
        for (size_t j = 0; j < size(); ++j) {
            result += static_cast<long double>(weights_[i]) *
                      static_cast<long double>(covariance[i][j]) *
                      static_cast<long double>(weights_[j]);
        }
    }
    if (result < 0.0L && abs(result) <= kWeightTolerance) {
        result = 0.0L;
    }
    if (result < 0.0L) {
        throw invalid_argument("portfolio variance cannot be negative");
    }
    return static_cast<double>(result);
}

double Portfolio::volatility(const vector<vector<double>>& covariance) const {
    return sqrt(variance(covariance));
}

vector<double> Portfolio::marginalRiskContributions(
    const vector<vector<double>>& covariance) const {
    validateCovariance(covariance, size());
    double portfolioVolatility = volatility(covariance);
    if (nearlyZero(portfolioVolatility)) {
        throw domain_error("marginal risk contributions are undefined at zero volatility");
    }

    vector<double> result(size(), 0.0);
    for (size_t i = 0; i < size(); ++i) {
        long double covarianceTimesWeights = 0.0L;
        for (size_t j = 0; j < size(); ++j) {
            covarianceTimesWeights +=
                static_cast<long double>(covariance[i][j]) *
                static_cast<long double>(weights_[j]);
        }
        result[i] = static_cast<double>(
            covarianceTimesWeights / static_cast<long double>(portfolioVolatility));
    }
    return result;
}

vector<double> Portfolio::riskContributions(
    const vector<vector<double>>& covariance) const {
    const vector<double> marginal = marginalRiskContributions(covariance);
    vector<double> result(size(), 0.0);
    for (size_t i = 0; i < size(); ++i) {
        result[i] = weights_[i] * marginal[i];
    }
    return result;
}

double Portfolio::diversificationRatio(
    const vector<vector<double>>& covariance) const {
    validateCovariance(covariance, size());
    const double portfolioVolatility = volatility(covariance);
    if (nearlyZero(portfolioVolatility)) {
        throw domain_error("diversification ratio is undefined at zero volatility");
    }

    long double weightedVolatility = 0.0L;
    for (size_t i = 0; i < size(); ++i) {
        const long double assetVariance =
            static_cast<long double>(covariance[i][i]);
        if (assetVariance < 0.0L) {
            throw invalid_argument("asset variances cannot be negative");
        }
        const long double assetVolatility = sqrt(assetVariance);
        weightedVolatility += abs(static_cast<long double>(weights_[i])) *
                              assetVolatility;
    }
    return static_cast<double>(
        weightedVolatility / static_cast<long double>(portfolioVolatility));
}

} // namespace qre
