#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "qre/StochasticVolatility.hpp"

using namespace qre;
using namespace std;

TEST(StochasticVolatility, HestonSimulationIsSeededAndHasChangingVariance) {
    const HestonParameters parameters{
        0.05, 2.0, 0.04, 0.35, -0.6, 0.04};
    const HestonSimulation first =
        StochasticVolatility::simulateHeston(parameters, 100, 80, 1.0 / 252.0,
                                             191);
    const HestonSimulation repeated =
        StochasticVolatility::simulateHeston(parameters, 100, 80, 1.0 / 252.0,
                                             191);
    EXPECT_EQ(first.returns, repeated.returns);
    EXPECT_EQ(first.variances, repeated.variances);

    bool varianceChanged = false;
    for (size_t path = 0; path < first.returns.size(); ++path) {
        ASSERT_EQ(first.returns[path].size(), 80u);
        ASSERT_EQ(first.variances[path].size(), 80u);
        for (size_t time = 0; time < first.returns[path].size(); ++time) {
            EXPECT_TRUE(isfinite(first.returns[path][time]));
            EXPECT_GE(first.variances[path][time], 0.0);
            if (time > 0 &&
                first.variances[path][time] != first.variances[path][0]) {
                varianceChanged = true;
            }
        }
    }
    EXPECT_TRUE(varianceChanged);
}

TEST(StochasticVolatility, FullTruncationKeepsNegativeVarianceOutOfPaths) {
    const HestonParameters parameters{0.0, 10.0, 0.0, 0.0, 0.0, 0.01};
    const HestonSimulation simulation =
        StochasticVolatility::simulateHeston(parameters, 1, 4, 1.0, 4);

    ASSERT_EQ(simulation.variances[0].size(), 4u);
    EXPECT_DOUBLE_EQ(simulation.variances[0][0], 0.01);
    EXPECT_DOUBLE_EQ(simulation.variances[0][1], 0.0);
    EXPECT_DOUBLE_EQ(simulation.variances[0][2], 0.0);
    EXPECT_DOUBLE_EQ(simulation.variances[0][3], 0.0);
    EXPECT_DOUBLE_EQ(simulation.returns[0][1], 0.0);
}

TEST(StochasticVolatility, RejectsInvalidInputs) {
    EXPECT_THROW(StochasticVolatility::simulateHeston(
                     {0.0, 1.0, 0.04, 0.2, 1.1, 0.04}, 10, 2, 0.01, 1),
                 invalid_argument);
    EXPECT_THROW(StochasticVolatility::simulateHeston(
                     {0.0, 1.0, 0.04, 0.2, 0.0, 0.04}, 10, 2, 0.0, 1),
                 invalid_argument);
}
