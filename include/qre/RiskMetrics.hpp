#pragma once

#include <cstddef>
#include <vector>

using namespace std;

namespace qre {

// Stateless portfolio risk calculations.
// VaR, CVaR and ratios use return observations as decimal values.
// Report VaR and CVaR as positive losses.
class RiskMetrics {
public:
    static constexpr double DefaultConfidence = 0.95;

    // Confidence may be decimal (0.95) or percentage (95).
    static double historicalVaR(const vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double parametricVaR(const vector<double>& returns,
                                double confidence = DefaultConfidence);

    static double historicalCVaR(const vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double parametricCVaR(const vector<double>& returns,
                                 double confidence = DefaultConfidence);
    static double cvar(const vector<double>& returns,
                       double confidence = DefaultConfidence);

    // Prices or portfolio wealth values are used to find peak-to-trough losses.
    static double maximumDrawdown(const vector<double>& prices);
    static double maxDrawdown(const vector<double>& prices);

    // riskFreeRate is the per-period rate; annualization assumes 252 periods.
    static double sharpeRatio(const vector<double>& returns,
                              double riskFreeRate = 0.0,
                              size_t periodsPerYear = 252);

    static double sortinoRatio(const vector<double>& returns,
                               double targetReturn = 0.0,
                               size_t periodsPerYear = 252);

    // Benchmark and portfolio returns must have matching observation counts.
    static double trackingError(const vector<double>& portfolioReturns,
                                const vector<double>& benchmarkReturns,
                                size_t periodsPerYear = 252);

private:
    static void validateReturns(const vector<double>& returns);
    static double normalizeConfidence(double confidence);
};

} // namespace qre
