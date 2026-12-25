#include <gtest/gtest.h>

#include <bits/stdc++.h>

#include "qre/RiskMetrics.hpp"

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

TEST(RiskMetrics, MaximumDrawdownUsesPeakToTroughLoss) {
    const vector<double> prices{100.0, 120.0, 90.0, 110.0, 80.0};

    EXPECT_NEAR(RiskMetrics::maximumDrawdown(prices),
                (120.0 - 80.0) / 120.0, 1e-12);
    EXPECT_NEAR(RiskMetrics::maxDrawdown(prices),
                (120.0 - 80.0) / 120.0, 1e-12);
}
