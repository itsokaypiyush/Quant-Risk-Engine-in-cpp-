#pragma once

#include <cstddef>
#include <vector>

namespace qre {

// Stateless portfolio risk calculations.
// VaR, CVaR and ratios use return observations as decimal values.
// Report VaR and CVaR as positive losses.
class RiskMetrics {
public:
    static constexpr double DefaultConfidence = 0.95;

    // Confidence may be decimal (0.95) or percentage (95).
    static double historicalVaR(const std::vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double parametricVaR(const std::vector<double>& returns,
                                double confidence = DefaultConfidence);

    static double historicalCVaR(const std::vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double parametricCVaR(const std::vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double cvar(const std::vector<double>& returns,
                       double confidence = DefaultConfidence);

    // Prices or portfolio wealth values are used to find peak-to-trough losses.
    static double maximumDrawdown(const std::vector<double>& prices);
    static double maxDrawdown(const std::vector<double>& prices);

    // riskFreeRate is the per-period rate; annualization assumes 252 periods.
    static double sharpeRatio(const std::vector<double>& returns,
                              double riskFreeRate = 0.0,
                              std::size_t periodsPerYear = 252);

    static double sortinoRatio(const std::vector<double>& returns,
                               double targetReturn = 0.0,
                               std::size_t periodsPerYear = 252);

    // Benchmark and portfolio returns must have matching observation counts.
    static double trackingError(const std::vector<double>& portfolioReturns,
                                const std::vector<double>& benchmarkReturns,
                                std::size_t periodsPerYear = 252);

private:
    static void validateReturns(const std::vector<double>& returns);
    static double normalizeConfidence(double confidence);
};

} // namespace qre
