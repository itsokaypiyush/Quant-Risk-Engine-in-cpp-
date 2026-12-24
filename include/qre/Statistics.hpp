#pragma once

#include <vector>

namespace qre {

class Statistics {
public:
    // Variance and volatility use the sample denominator (n - 1).
    static double mean(const std::vector<double>& values);
    static double variance(const std::vector<double>& values);
    static double volatility(const std::vector<double>& values);
    static double annualizedVolatility(const std::vector<double>& values);
};

}  // namespace qre
