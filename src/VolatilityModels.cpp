#include "qre/VolatilityModels.hpp"

#include <bits/stdc++.h>

using namespace std;

namespace qre {
namespace {

void validateReturns(const vector<double>& returns, size_t minimumSize) {
    if (returns.size() < minimumSize) {
        throw invalid_argument("not enough return observations");
    }
    for (double value : returns) {
        if (!isfinite(value)) {
            throw invalid_argument("returns must be finite");
        }
    }
}

double sampleVariance(const vector<double>& values,
                      size_t begin,
                      size_t count) {
    long double sum = 0.0L;
    for (size_t i = begin; i < begin + count; ++i) {
        sum += static_cast<long double>(values[i]);
    }
    const long double mean = sum / static_cast<long double>(count);

    long double squaredDeviations = 0.0L;
    for (size_t i = begin; i < begin + count; ++i) {
        const long double deviation =
            static_cast<long double>(values[i]) - mean;
        squaredDeviations += deviation * deviation;
    }
    return static_cast<double>(
        squaredDeviations / static_cast<long double>(count - 1));
}

} // namespace

vector<double> VolatilityModels::rollingVariance(
    const vector<double>& returns,
    size_t window) {
    if (window < 2) {
        throw invalid_argument("rolling window must contain at least two returns");
    }
    validateReturns(returns, window);

    vector<double> result;
    result.reserve(returns.size() - window + 1);
    for (size_t end = window; end <= returns.size(); ++end) {
        result.push_back(sampleVariance(returns, end - window, window));
    }
    return result;
}

vector<double> VolatilityModels::rollingVolatility(
    const vector<double>& returns,
    size_t window) {
    vector<double> result = rollingVariance(returns, window);
    for (double& variance : result) {
        variance = sqrt(variance);
    }
    return result;
}

} // namespace qre
