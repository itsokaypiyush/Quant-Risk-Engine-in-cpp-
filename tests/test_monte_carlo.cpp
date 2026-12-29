#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <vector>

#include "qre/CovarianceCalculator.hpp"
#include "qre/MonteCarlo.hpp"
#include "qre/Statistics.hpp"

using namespace qre;
using namespace std;

TEST(MonteCarlo, SeededPathsReproduceAndMatchInputMoments) {
    const vector<double> means{0.001, -0.0005};
    const vector<vector<double>> covariance{
        {0.0004, 0.00015}, {0.00015, 0.0009}};
    const vector<double> weights{0.6, 0.4};

    const MonteCarloResult first = MonteCarlo::simulate(
        means, covariance, weights, 40000, 1, 1701);
    const MonteCarloResult repeated = MonteCarlo::simulate(
        means, covariance, weights, 40000, 1, 1701);
    EXPECT_EQ(first.paths, repeated.paths);
    EXPECT_EQ(first.portfolioReturns, repeated.portfolioReturns);

    vector<vector<double>> assetReturns(2);
    assetReturns[0].reserve(first.paths.size());
    assetReturns[1].reserve(first.paths.size());
    for (const auto& path : first.paths) {
        assetReturns[0].push_back(path[0][0]);
        assetReturns[1].push_back(path[0][1]);
    }
    const vector<vector<double>> simulatedCovariance =
        CovarianceCalculator::covarianceMatrix(assetReturns);
    for (size_t asset = 0; asset < means.size(); ++asset) {
        EXPECT_NEAR(Statistics::mean(assetReturns[asset]), means[asset],
                    0.0003);
        for (size_t other = 0; other < means.size(); ++other) {
            EXPECT_NEAR(simulatedCovariance[asset][other],
                        covariance[asset][other], 0.00002);
        }
    }
    EXPECT_GE(first.valueAtRisk, 0.0);
    EXPECT_GE(first.conditionalValueAtRisk, first.valueAtRisk);
}

TEST(MonteCarlo, RejectsInvalidCovarianceAndDimensions) {
    EXPECT_THROW(MonteCarlo::simulate({0.0}, {{1.0, 0.0}}, {1.0}, 10, 1, 1),
                 invalid_argument);
    EXPECT_THROW(MonteCarlo::simulate({0.0, 0.0}, {{1.0, 2.0}, {2.0, 1.0}},
                                      {1.0, 1.0}, 10, 1, 1),
                 invalid_argument);
    EXPECT_THROW(MonteCarlo::simulate({0.0}, {{1.0}}, {1.0}, 0, 1, 1),
                 invalid_argument);
}

TEST(MonteCarlo, PathStorageDoesNotChangeOutcomes) {
    const auto simulate = [](bool store) {
        return MonteCarlo::simulate({0, 0}, {{0.02, 0.01}, {0.01, 0.04}},
                                    {0.7, 0.3}, 200, 5, 42, 0.95, store);
    };
    const auto full = simulate(true);
    const auto compact = simulate(false);
    ASSERT_EQ(full.paths.size(), 200u);
    EXPECT_TRUE(compact.paths.empty());
    EXPECT_EQ(full.portfolioReturns, compact.portfolioReturns);
    EXPECT_EQ(full.valueAtRisk, compact.valueAtRisk);
    EXPECT_EQ(full.conditionalValueAtRisk, compact.conditionalValueAtRisk);
}
