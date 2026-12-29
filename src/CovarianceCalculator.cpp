#include "qre/CovarianceCalculator.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "qre/Statistics.hpp"

using namespace std;

namespace qre {
namespace {

void validatePair(const vector<double>& x, const vector<double>& y) {
    if (x.size() != y.size()) {
        throw invalid_argument("series must have matching lengths");
    }
    if (x.size() < 2) {
        throw invalid_argument("not enough observations");
    }
}

long double covarianceValue(const vector<double>& x, const vector<double>& y) {
    validatePair(x, y);
    long double xSum = 0.0L;
    long double ySum = 0.0L;
    for (size_t i = 0; i < x.size(); ++i) {
        if (!isfinite(x[i]) || !isfinite(y[i])) {
            throw invalid_argument("observations must be finite");
        }
        xSum += static_cast<long double>(x[i]);
        ySum += static_cast<long double>(y[i]);
    }
    const long double count = static_cast<long double>(x.size());
    const long double xMean = xSum / count;
    const long double yMean = ySum / count;
    long double crossDeviations = 0.0L;
    for (size_t i = 0; i < x.size(); ++i) {
        crossDeviations += (static_cast<long double>(x[i]) - xMean) *
                           (static_cast<long double>(y[i]) - yMean);
    }
    return crossDeviations / static_cast<long double>(x.size() - 1);
}

double asDouble(long double value) {
    const double result = static_cast<double>(value);
    if (!isfinite(result)) {
        throw overflow_error("statistic is outside the range of double");
    }
    return result;
}

}  // namespace

double CovarianceCalculator::covariance(const vector<double>& x,
                                        const vector<double>& y) {
    return asDouble(covarianceValue(x, y));
}

double CovarianceCalculator::correlation(const vector<double>& x,
                                         const vector<double>& y) {
    validatePair(x, y);
    const long double xVariance = static_cast<long double>(Statistics::variance(x));
    const long double yVariance = static_cast<long double>(Statistics::variance(y));
    if (xVariance == 0.0L || yVariance == 0.0L) {
        throw domain_error("correlation is undefined for a constant series");
    }
    const long double denominator = sqrt(xVariance) * sqrt(yVariance);
    return asDouble(covarianceValue(x, y) / denominator);
}

vector<vector<double>> CovarianceCalculator::covarianceMatrix(
    const vector<vector<double>>& series) {
    if (series.empty()) {
        throw invalid_argument("at least one series is required");
    }
    vector<vector<double>> matrix(
        series.size(), vector<double>(series.size()));
    for (size_t row = 0; row < series.size(); ++row) {
        for (size_t column = row; column < series.size(); ++column) {
            const double value = covariance(series[row], series[column]);
            matrix[row][column] = value;
            matrix[column][row] = value;
        }
    }
    return matrix;
}

vector<vector<double>> CovarianceCalculator::correlationMatrix(
    const vector<vector<double>>& series) {
    if (series.empty()) {
        throw invalid_argument("at least one series is required");
    }
    vector<vector<double>> matrix(
        series.size(), vector<double>(series.size()));
    for (size_t row = 0; row < series.size(); ++row) {
        for (size_t column = row; column < series.size(); ++column) {
            const double value = correlation(series[row], series[column]);
            matrix[row][column] = value;
            matrix[column][row] = value;
        }
    }
    return matrix;
}

double CovarianceCalculator::beta(const vector<double>& asset,
                                  const vector<double>& market) {
    validatePair(asset, market);
    const double marketVariance = Statistics::variance(market);
    if (marketVariance == 0.0) {
        throw domain_error("beta is undefined for a constant market series");
    }
    return asDouble(covarianceValue(asset, market) /
                    static_cast<long double>(marketVariance));
}

}  // namespace qre
