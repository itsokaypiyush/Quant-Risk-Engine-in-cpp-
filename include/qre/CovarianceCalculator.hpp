#pragma once

#include <vector>

namespace qre {

class CovarianceCalculator {
public:
    // Correlation throws std::domain_error when either series has zero variance.
    static double covariance(const std::vector<double>& x, const std::vector<double>& y);
    static double correlation(const std::vector<double>& x, const std::vector<double>& y);

    // Each input vector is one asset's time series.
    static std::vector<std::vector<double>> covarianceMatrix(
        const std::vector<std::vector<double>>& series);
    static std::vector<std::vector<double>> correlationMatrix(
        const std::vector<std::vector<double>>& series);

    static double beta(const std::vector<double>& asset, const std::vector<double>& market);
};

}  // namespace qre
