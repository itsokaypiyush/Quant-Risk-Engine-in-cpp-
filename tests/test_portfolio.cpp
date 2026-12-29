#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "qre/Portfolio.hpp"

using namespace qre;
using namespace std;

TEST(Portfolio, CalculatesTwoAssetMetricsByHand) {
    Portfolio portfolio({"A", "B"}, {0.6, 0.4});
    const vector<double> meanReturns{0.10, 0.20};
    const vector<vector<double>> covariance{
        {0.0400, 0.0100},
        {0.0100, 0.0900}};

    EXPECT_NEAR(portfolio.expectedReturn(meanReturns), 0.14, 1e-12);
    EXPECT_NEAR(portfolio.variance(covariance), 0.0336, 1e-12);

    const double volatility = portfolio.volatility(covariance);
    EXPECT_NEAR(volatility, sqrt(0.0336), 1e-12);

    const vector<double> marginal = portfolio.marginalRiskContributions(covariance);
    EXPECT_NEAR(marginal[0], 0.028 / volatility, 1e-12);
    EXPECT_NEAR(marginal[1], 0.042 / volatility, 1e-12);

    const vector<double> contributions = portfolio.riskContributions(covariance);
    EXPECT_NEAR(contributions[0] + contributions[1], volatility, 1e-12);
    EXPECT_NEAR(portfolio.diversificationRatio(covariance),
                (0.6 * 0.2 + 0.4 * 0.3) / volatility, 1e-12);
}

TEST(Portfolio, ReportsGrossAndNetExposureWithShortPositions) {
    Portfolio portfolio({"A", "B"}, {1.2, -0.2});
    EXPECT_NEAR(portfolio.grossExposure(), 1.4, 1e-12);
    EXPECT_NEAR(portfolio.netExposure(), 1.0, 1e-12);
}

TEST(Portfolio, RejectsInvalidPortfolioAndMatrixInputs) {
    EXPECT_THROW(Portfolio({"A", "B"}, {0.5, 0.4}), invalid_argument);
    EXPECT_THROW(Portfolio({"A", "A"}, {0.5, 0.5}), invalid_argument);
    EXPECT_THROW(Portfolio({"", "B"}, {0.5, 0.5}), invalid_argument);

    Portfolio portfolio({"A", "B"}, {0.5, 0.5});
    EXPECT_THROW(portfolio.expectedReturn({0.1}), invalid_argument);
    EXPECT_THROW(portfolio.variance({{0.1, 0.0}}), invalid_argument);
    EXPECT_THROW(portfolio.variance({{0.1, 0.2}, {0.3, 0.1}}),
                 invalid_argument);
}

TEST(Portfolio, RejectsZeroPortfolioVolatility) {
    Portfolio portfolio({"A", "B"}, {0.5, 0.5});
    const vector<vector<double>> zeroCovariance{
        {0.0, 0.0},
        {0.0, 0.0}};

    EXPECT_THROW(portfolio.riskContributions(zeroCovariance), domain_error);
    EXPECT_THROW(portfolio.diversificationRatio(zeroCovariance), domain_error);
}
