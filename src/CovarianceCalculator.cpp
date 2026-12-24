#include "qre/CovarianceCalculator.hpp"

#include <cmath>
#include <stdexcept>

#include "qre/Statistics.hpp"

namespace qre {
namespace {

void validatePair(const std::vector<double>& x, const std::vector<double>& y) {
    if (x.size() != y.size()) {
        throw std::invalid_argument("series must have matching lengths");
    }
    if (x.size() < 2) {
        throw std::invalid_argument("not enough observations");
    }
}

long double covarianceValue(const std::vector<double>& x, const std::vector<double>& y) {
    validatePair(x, y);
    long double xSum = 0.0L;
    long double ySum = 0.0L;
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (!std::isfinite(x[i]) || !std::isfinite(y[i])) {
            throw std::invalid_argument("observations must be finite");
        }
        xSum += static_cast<long double>(x[i]);
        ySum += static_cast<long double>(y[i]);
    }
    const long double count = static_cast<long double>(x.size());
    const long double xMean = xSum / count;
    const long double yMean = ySum / count;
    long double crossDeviations = 0.0L;
    for (std::size_t i = 0; i < x.size(); ++i) {
        crossDeviations += (static_cast<long double>(x[i]) - xMean) *
                           (static_cast<long double>(y[i]) - yMean);
    }
    return crossDeviations / static_cast<long double>(x.size() - 1);
}

double asDouble(long double value) {
    const double result = static_cast<double>(value);
    if (!std::isfinite(result)) {
        throw std::overflow_error("statistic is outside the range of double");
    }
    return result;
}

}  // namespace

double CovarianceCalculator::covariance(const std::vector<double>& x,
                                        const std::vector<double>& y) {
    return asDouble(covarianceValue(x, y));
}

double CovarianceCalculator::correlation(const std::vector<double>& x,
                                         const std::vector<double>& y) {
    validatePair(x, y);
    const long double xVariance = static_cast<long double>(Statistics::variance(x));
    const long double yVariance = static_cast<long double>(Statistics::variance(y));
    if (xVariance == 0.0L || yVariance == 0.0L) {
        throw std::domain_error("correlation is undefined for a constant series");
    }
    const long double denominator = std::sqrt(xVariance) * std::sqrt(yVariance);
    return asDouble(covarianceValue(x, y) / denominator);
}

std::vector<std::vector<double>> CovarianceCalculator::covarianceMatrix(
    const std::vector<std::vector<double>>& series) {
    if (series.empty()) {
        throw std::invalid_argument("at least one series is required");
    }
    std::vector<std::vector<double>> matrix(
        series.size(), std::vector<double>(series.size()));
    for (std::size_t row = 0; row < series.size(); ++row) {
        for (std::size_t column = row; column < series.size(); ++column) {
            const double value = covariance(series[row], series[column]);
            matrix[row][column] = value;
            matrix[column][row] = value;
        }
    }
    return matrix;
}

std::vector<std::vector<double>> CovarianceCalculator::correlationMatrix(
    const std::vector<std::vector<double>>& series) {
    if (series.empty()) {
        throw std::invalid_argument("at least one series is required");
    }
    std::vector<std::vector<double>> matrix(
        series.size(), std::vector<double>(series.size()));
    for (std::size_t row = 0; row < series.size(); ++row) {
        for (std::size_t column = row; column < series.size(); ++column) {
            const double value = correlation(series[row], series[column]);
            matrix[row][column] = value;
            matrix[column][row] = value;
        }
    }
    return matrix;
}

double CovarianceCalculator::beta(const std::vector<double>& asset,
                                  const std::vector<double>& market) {
    validatePair(asset, market);
    const double marketVariance = Statistics::variance(market);
    if (marketVariance == 0.0) {
        throw std::domain_error("beta is undefined for a constant market series");
    }
    return asDouble(covarianceValue(asset, market) /
                    static_cast<long double>(marketVariance));
}

}  // namespace qre
