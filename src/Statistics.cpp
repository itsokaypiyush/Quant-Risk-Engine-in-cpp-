#include "qre/Statistics.hpp"

#include <cmath>
#include <stdexcept>

namespace qre {
namespace {

void validate(const std::vector<double>& values, std::size_t minimumSize) {
    if (values.size() < minimumSize) {
        throw std::invalid_argument("not enough observations");
    }
    for (double value : values) {
        if (!std::isfinite(value)) {
            throw std::invalid_argument("observations must be finite");
        }
    }
}

double asDouble(long double value) {
    const double result = static_cast<double>(value);
    if (!std::isfinite(result)) {
        throw std::overflow_error("statistic is outside the range of double");
    }
    return result;
}

long double meanValue(const std::vector<double>& values) {
    long double sum = 0.0L;
    for (double value : values) {
        sum += static_cast<long double>(value);
    }
    return sum / static_cast<long double>(values.size());
}

}  // namespace

double Statistics::mean(const std::vector<double>& values) {
    validate(values, 1);
    return asDouble(meanValue(values));
}

double Statistics::variance(const std::vector<double>& values) {
    validate(values, 2);
    const long double average = meanValue(values);
    long double squaredDeviations = 0.0L;
    for (double value : values) {
        const long double deviation = static_cast<long double>(value) - average;
        squaredDeviations += deviation * deviation;
    }
    return asDouble(squaredDeviations / static_cast<long double>(values.size() - 1));
}

double Statistics::volatility(const std::vector<double>& values) {
    return std::sqrt(variance(values));
}

double Statistics::annualizedVolatility(const std::vector<double>& values) {
    return asDouble(static_cast<long double>(volatility(values)) * std::sqrt(252.0L));
}

}  // namespace qre
