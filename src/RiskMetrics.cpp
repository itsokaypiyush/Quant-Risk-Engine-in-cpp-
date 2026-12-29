#include "qre/RiskMetrics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "qre/Statistics.hpp"

using namespace std;

namespace qre {

namespace {

constexpr double kZeroTolerance = 1e-12;

bool nearlyEqual(double left, double right) {
    return abs(left - right) <= kZeroTolerance;
}

double inverseNormalCdf(double probability) {
    // Acklam's rational approximation. It is accurate across the central
    // range used for 95% and 99% confidence VaR.
    if (probability <= 0.0 || probability >= 1.0) {
        throw invalid_argument("probability must be between 0 and 1");
    }

    static const double a[6] = {
        -3.969683028665376e+01, 2.209460984245205e+02,
        -2.759285104469687e+02, 1.383577518672690e+02,
        -3.066479806614716e+01, 2.506628277459239e+00};
    static const double b[5] = {
        -5.447609879822406e+01, 1.615858368580409e+02,
        -1.556989798598866e+02, 6.680131188771972e+01,
        -1.328068155288572e+01};
    static const double c[6] = {
        -7.784894002430293e-03, -3.223964580411365e-01,
        -2.400758277161838e+00, -2.549732539343734e+00,
        4.374664141464968e+00, 2.938163982698783e+00};
    static const double d[4] = {
        7.784695709041462e-03, 3.224671290700398e-01,
        2.445134137142996e+00, 3.754408661907416e+00};

    double result = 0.0;
    if (probability < 0.02425) {
        const double q = sqrt(-2.0 * log(probability));
        result = (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
                 ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    } else if (probability > 0.97575) {
        const double q = sqrt(-2.0 * log1p(-probability));
        result = -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
                 ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
    } else {
        const double q = probability - 0.5;
        const double r = q * q;
        result = (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
                 (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
    }
    return result;
}

} // namespace

void RiskMetrics::validateReturns(const vector<double>& returns) {
    if (returns.empty()) {
        throw invalid_argument("return series cannot be empty");
    }
    for (double value : returns) {
        if (!isfinite(value)) {
            throw invalid_argument("returns must be finite");
        }
    }
}

double RiskMetrics::normalizeConfidence(double confidence) {
    if (confidence > 1.0) {
        if (confidence < 1.5) {
            throw invalid_argument("confidence must be between 0 and 1");
        }
        confidence /= 100.0;
    }
    if (!isfinite(confidence) || confidence <= 0.0 || confidence >= 1.0) {
        throw invalid_argument("confidence must be between 0 and 1");
    }
    return confidence;
}

double RiskMetrics::historicalVaR(const vector<double>& returns,
                                  double confidence) {
    validateReturns(returns);
    confidence = normalizeConfidence(confidence);

    vector<double> sortedReturns = returns;
    sort(sortedReturns.begin(), sortedReturns.end());

    const double position =
        static_cast<double>(sortedReturns.size() - 1) * (1.0 - confidence);
    const size_t lower = static_cast<size_t>(floor(position));
    const size_t upper = static_cast<size_t>(ceil(position));
    const double fraction = position - static_cast<double>(lower);
    const double percentile =
        sortedReturns[lower] * (1.0 - fraction) +
        sortedReturns[upper] * fraction;
    return max(0.0, -percentile);
}

double RiskMetrics::parametricVaR(const vector<double>& returns,
                                  double confidence) {
    validateReturns(returns);
    confidence = normalizeConfidence(confidence);
    if (returns.size() < 2) {
        throw invalid_argument("parametric VaR requires at least two returns");
    }

    const double mean = Statistics::mean(returns);
    const double volatility = Statistics::volatility(returns);
    const double zScore = inverseNormalCdf(confidence);
    const double lossThreshold = mean - zScore * volatility;
    return max(0.0, -lossThreshold);
}

double RiskMetrics::historicalCVaR(const vector<double>& returns,
                                   double confidence) {
    validateReturns(returns);
    confidence = normalizeConfidence(confidence);

    vector<double> sortedReturns = returns;
    sort(sortedReturns.begin(), sortedReturns.end());
    // Roundoff can push an integral tail size just above its boundary.
    const size_t tailCount =
        max<size_t>(1, static_cast<size_t>(
            ceil(static_cast<double>(sortedReturns.size()) *
                 (1.0 - confidence) - 1e-9)));

    long double tailSum = 0.0L;
    for (size_t i = 0; i < tailCount; ++i) {
        tailSum += static_cast<long double>(sortedReturns[i]);
    }
    const double averageTailReturn =
        static_cast<double>(tailSum / static_cast<long double>(tailCount));
    return max(0.0, -averageTailReturn);
}

double RiskMetrics::cvar(const vector<double>& returns,
                         double confidence) {
    return historicalCVaR(returns, confidence);
}

double RiskMetrics::parametricCVaR(const vector<double>& returns,
                                  double confidence) {
    validateReturns(returns);
    confidence = normalizeConfidence(confidence);
    if (returns.size() < 2) {
        throw invalid_argument("parametric CVaR requires at least two returns");
    }

    const double mean = Statistics::mean(returns);
    const double volatility = Statistics::volatility(returns);
    const double zScore = inverseNormalCdf(confidence);
    const double density =
        exp(-0.5 * zScore * zScore) / sqrt(2.0 * acos(-1.0));
    const double expectedLoss =
        static_cast<double>(
            static_cast<long double>(volatility) *
                static_cast<long double>(density /
                                         (1.0 - confidence)) -
            static_cast<long double>(mean));
    return max(0.0, expectedLoss);
}
double RiskMetrics::maximumDrawdown(const vector<double>& prices) {
    if (prices.empty()) {
        throw invalid_argument("price series cannot be empty");
    }
    if (prices.size() < 2) {
        throw invalid_argument("maximum drawdown requires at least two prices");
    }

    double peak = prices.front();
    if (!isfinite(peak) || peak <= 0.0) {
        throw invalid_argument("prices must be finite and positive");
    }

    double maximumLoss = 0.0;
    for (double price : prices) {
        if (!isfinite(price) || price <= 0.0) {
            throw invalid_argument("prices must be finite and positive");
        }
        peak = max(peak, price);
        const double drawdown = (peak - price) / peak;
        maximumLoss = max(maximumLoss, drawdown);
    }
    return maximumLoss;
}

double RiskMetrics::maxDrawdown(const vector<double>& prices) {
    return maximumDrawdown(prices);
}

double RiskMetrics::sharpeRatio(const vector<double>& returns,
                                double riskFreeRate,
                                size_t periodsPerYear) {
    validateReturns(returns);
    if (returns.size() < 2) {
        throw invalid_argument("Sharpe ratio requires at least two returns");
    }
    if (!isfinite(riskFreeRate) || periodsPerYear == 0) {
        throw invalid_argument("risk-free rate and periods per year must be valid");
    }

    const double mean = Statistics::mean(returns);
    const double volatility = Statistics::volatility(returns);
    if (nearlyEqual(volatility, 0.0)) {
        throw domain_error("Sharpe ratio is undefined at zero volatility");
    }
    return ((mean - riskFreeRate) / volatility) * sqrt(static_cast<double>(periodsPerYear));
}

double RiskMetrics::sortinoRatio(const vector<double>& returns,
                                 double targetReturn,
                                 size_t periodsPerYear) {
    validateReturns(returns);
    if (!isfinite(targetReturn) || periodsPerYear == 0) {
        throw invalid_argument("target return and periods per year must be valid");
    }

    long double downsideSquared = 0.0L;
    size_t downsideCount = 0;
    long double meanSum = 0.0L;
    for (double value : returns) {
        meanSum += static_cast<long double>(value);
        if (value < targetReturn) {
            const long double difference =
                static_cast<long double>(value) - static_cast<long double>(targetReturn);
            downsideSquared += difference * difference;
            ++downsideCount;
        }
    }
    if (downsideCount == 0) {
        throw domain_error("Sortino ratio is undefined without downside returns");
    }

    const double mean = static_cast<double>(
        meanSum / static_cast<long double>(returns.size()));
    const double downsideDeviation = sqrt(
        static_cast<double>(downsideSquared /
                            static_cast<long double>(returns.size())));
    if (nearlyEqual(downsideDeviation, 0.0)) {
        throw domain_error("Sortino ratio is undefined at zero downside deviation");
    }
    return ((mean - targetReturn) / downsideDeviation) *
           sqrt(static_cast<double>(periodsPerYear));
}

double RiskMetrics::trackingError(const vector<double>& portfolioReturns,
                                  const vector<double>& benchmarkReturns,
                                  size_t periodsPerYear) {
    validateReturns(portfolioReturns);
    validateReturns(benchmarkReturns);
    if (portfolioReturns.size() != benchmarkReturns.size()) {
        throw invalid_argument("portfolio and benchmark returns must have matching lengths");
    }
    if (periodsPerYear == 0) {
        throw invalid_argument("periods per year must be positive");
    }
    if (portfolioReturns.size() < 2) {
        throw invalid_argument("tracking error requires at least two observations");
    }

    vector<double> differences;
    differences.reserve(portfolioReturns.size());
    for (size_t i = 0; i < portfolioReturns.size(); ++i) {
        differences.push_back(portfolioReturns[i] - benchmarkReturns[i]);
    }
    const double annualization = sqrt(static_cast<double>(periodsPerYear));
    return Statistics::volatility(differences) * annualization;
}

} // namespace qre
