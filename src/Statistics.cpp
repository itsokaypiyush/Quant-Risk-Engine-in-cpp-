#include "qre/Statistics.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

using namespace std;

namespace qre {
namespace {

void validate(const vector<double>& values, size_t minimumSize) {
    if (values.size() < minimumSize) {
        throw invalid_argument("not enough observations");
    }
    for (double value : values) {
        if (!isfinite(value)) {
            throw invalid_argument("observations must be finite");
        }
    }
}

double asDouble(long double value) {
    const double result = static_cast<double>(value);
    if (!isfinite(result)) {
        throw overflow_error("statistic is outside the range of double");
    }
    return result;
}

long double meanValue(const vector<double>& values) {
    long double sum = 0.0L;
    for (double value : values) {
        sum += static_cast<long double>(value);
    }
    return sum / static_cast<long double>(values.size());
}

}  // namespace

double Statistics::mean(const vector<double>& values) {
    validate(values, 1);
    return asDouble(meanValue(values));
}

double Statistics::variance(const vector<double>& values) {
    validate(values, 2);
    const long double average = meanValue(values);
    long double squaredDeviations = 0.0L;
    long double residual = 0.0L;
    for (double value : values) {
        const long double deviation = static_cast<long double>(value) - average;
        squaredDeviations += deviation * deviation;
        residual += deviation;
    }
    // Correct for rounding of the sample mean when observations have a large offset.
    squaredDeviations -= residual * (residual / static_cast<long double>(values.size()));
    return asDouble(squaredDeviations / static_cast<long double>(values.size() - 1));
}

double Statistics::volatility(const vector<double>& values) {
    return sqrt(variance(values));
}

double Statistics::annualizedVolatility(const vector<double>& values) {
    return asDouble(static_cast<long double>(volatility(values)) * sqrt(252.0L));
}

}  // namespace qre
