#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "qre/RiskMetrics.hpp"
#include "qre/Statistics.hpp"

using namespace qre;
using namespace std;

TEST(RiskMetrics, HistoricalAndParametricVaR) {
    const vector<double> returns{-0.10, -0.05, -0.02, 0.01, 0.03, 0.05};

    EXPECT_NEAR(RiskMetrics::historicalVaR(returns, 0.95), 0.0875, 1e-12);
    EXPECT_NEAR(RiskMetrics::historicalVaR(returns, 95), 0.0875, 1e-12);
    EXPECT_GE(RiskMetrics::parametricVaR(returns, 0.95), 0.0);
    EXPECT_GT(RiskMetrics::parametricVaR(
                  {-0.20, -0.15, -0.10, -0.05, 0.05, 0.10}, 0.95),
              0.0);
    EXPECT_THROW(RiskMetrics::historicalVaR(returns, 1.2), invalid_argument);
}

TEST(RiskMetrics, HistoricalAndParametricCVaR) {
    const vector<double> returns{-0.10, -0.05, -0.02, 0.01, 0.03, 0.05};

    EXPECT_NEAR(RiskMetrics::historicalCVaR(returns, 0.95), 0.10, 1e-12);
    EXPECT_NEAR(RiskMetrics::cvar(returns, 95), 0.10, 1e-12);
    EXPECT_GT(RiskMetrics::parametricCVaR(
                  {-0.20, -0.15, -0.10, -0.05, 0.05, 0.10}, 0.95),
              0.0);
}

TEST(RiskMetrics, HistoricalCVaRUsesExactTailCountAtIntegerBoundaries) {
    vector<double> returns;
    for (int i = 1; i <= 100; ++i) {
        returns.push_back(-0.001 * i);
    }

    EXPECT_NEAR(RiskMetrics::historicalCVaR(returns, 0.95), 0.098, 1e-12);
    EXPECT_NEAR(RiskMetrics::historicalCVaR(returns, 0.99), 0.100, 1e-12);
}

TEST(RiskMetrics, MaximumDrawdownUsesPeakToTroughLoss) {
    const vector<double> prices{100.0, 120.0, 90.0, 110.0, 80.0};

    EXPECT_NEAR(RiskMetrics::maximumDrawdown(prices),
                (120.0 - 80.0) / 120.0, 1e-12);
    EXPECT_NEAR(RiskMetrics::maxDrawdown(prices),
                (120.0 - 80.0) / 120.0, 1e-12);
}

TEST(RiskMetrics, SharpeAndSortinoRatios) {
    const vector<double> returns{-0.02, 0.01, 0.03, -0.01};

    const double mean = Statistics::mean(returns);
    const double volatility = Statistics::volatility(returns);
    const double expectedSharpe =
        (mean / volatility) * sqrt(252.0);
    EXPECT_NEAR(RiskMetrics::sharpeRatio(returns, 0.0, 252),
                expectedSharpe, 1e-12);

    const double downsideDeviation =
        sqrt((0.0004 + 0.0001) / 4.0);
    const double expectedSortino =
        (mean / downsideDeviation) * sqrt(252.0);
    EXPECT_NEAR(RiskMetrics::sortinoRatio(returns, 0.0, 252),
                expectedSortino, 1e-12);
}

TEST(RiskMetrics, TrackingErrorUsesActiveReturnVolatility) {
    const vector<double> portfolioReturns{0.12, 0.08, -0.02, 0.05};
    const vector<double> benchmarkReturns{0.10, 0.10, 0.00, 0.02};

    const double expected =
        Statistics::volatility({0.02, -0.02, -0.02, 0.03}) * sqrt(252.0);
    EXPECT_NEAR(RiskMetrics::trackingError(
                    portfolioReturns, benchmarkReturns, 252),
                expected, 1e-12);

    EXPECT_THROW(RiskMetrics::trackingError({0.01}, {0.01, 0.02}),
                 invalid_argument);
}

TEST(RiskMetrics, ParametricRiskMatchesNormalReference) {
    const vector<double> returns{-0.02, -0.01, 0.0, 0.01, 0.02};
    EXPECT_NEAR(RiskMetrics::parametricVaR(returns, 0.95), 0.0260074194, 1e-8);
    EXPECT_NEAR(RiskMetrics::parametricCVaR(returns, 0.95), 0.0326143532, 1e-8);
}
