#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "qre/CovarianceCalculator.hpp"
#include "qre/Statistics.hpp"

using namespace qre;
using namespace std;

TEST(Statistics, MatchesSampleCalculations) {
    const vector<double> values{1.0, 2.0, 3.0, 4.0};
    EXPECT_DOUBLE_EQ(Statistics::mean(values), 2.5);
    EXPECT_NEAR(Statistics::variance(values), 5.0 / 3.0, 1e-12);
    EXPECT_NEAR(Statistics::volatility(values), sqrt(5.0 / 3.0), 1e-12);
    EXPECT_NEAR(Statistics::annualizedVolatility(values),
                sqrt(5.0 / 3.0) * sqrt(252.0), 1e-12);
}

TEST(Statistics, RejectsInsufficientOrNonFiniteObservations) {
    EXPECT_THROW(Statistics::mean({}), invalid_argument);
    EXPECT_THROW(Statistics::variance({1.0}), invalid_argument);
    EXPECT_THROW(Statistics::mean({1.0, numeric_limits<double>::infinity()}),
                 invalid_argument);
}

TEST(Statistics, PreservesPrecisionForLargeOffsetValues) {
    const vector<double> values{1.0e16, 1.0e16 + 2.0, 1.0e16 + 4.0, 1.0e16 + 6.0};
    EXPECT_NEAR(Statistics::variance(values), 20.0 / 3.0, 1e-12);
}

TEST(CovarianceCalculator, CalculatesCovarianceCorrelationAndBeta) {
    const vector<double> asset{1.0, 2.0, 3.0};
    const vector<double> market{2.0, 4.0, 6.0};
    EXPECT_NEAR(CovarianceCalculator::covariance(asset, market), 2.0, 1e-12);
    EXPECT_NEAR(CovarianceCalculator::correlation(asset, market), 1.0, 1e-12);
    EXPECT_NEAR(CovarianceCalculator::beta(market, asset), 2.0, 1e-12);
}

TEST(CovarianceCalculator, BuildsSymmetricMatrices) {
    const vector<vector<double>> series{
        {1.0, 2.0, 3.0}, {2.0, 4.0, 6.0}, {3.0, 2.0, 1.0}};

    const auto covariance = CovarianceCalculator::covarianceMatrix(series);
    EXPECT_NEAR(covariance[0][1], 2.0, 1e-12);
    EXPECT_DOUBLE_EQ(covariance[0][1], covariance[1][0]);
    EXPECT_NEAR(covariance[0][2], -1.0, 1e-12);

    const auto correlation = CovarianceCalculator::correlationMatrix(series);
    EXPECT_DOUBLE_EQ(correlation[0][0], 1.0);
    EXPECT_NEAR(correlation[0][1], 1.0, 1e-12);
    EXPECT_NEAR(correlation[0][2], -1.0, 1e-12);
    EXPECT_DOUBLE_EQ(correlation[1][2], correlation[2][1]);
}

TEST(CovarianceCalculator, RejectsInvalidInputsAndUndefinedMeasures) {
    EXPECT_THROW(CovarianceCalculator::covariance({1.0, 2.0}, {1.0}), invalid_argument);
    EXPECT_THROW(CovarianceCalculator::covariance({1.0}, {1.0}), invalid_argument);
    EXPECT_THROW(CovarianceCalculator::correlation({2.0, 2.0}, {1.0, 2.0}),
                 domain_error);
    EXPECT_THROW(CovarianceCalculator::beta({1.0, 2.0}, {3.0, 3.0}), domain_error);
    EXPECT_THROW(CovarianceCalculator::correlationMatrix({{1.0, 1.0}}),
                 domain_error);
    EXPECT_THROW(CovarianceCalculator::covarianceMatrix({{1.0, 2.0}, {1.0}}),
                 invalid_argument);
}

TEST(Statistics, VarianceRetainsFractionalOffsetsAtLargeMagnitudes) {
    EXPECT_NEAR(Statistics::variance({1e16, 1e16, 1e16 + 2}), 4.0 / 3.0, 1e-12);
}
