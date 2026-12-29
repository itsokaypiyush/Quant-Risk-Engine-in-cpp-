#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

#include "qre/ExtremeValueTheory.hpp"

using namespace qre;
using namespace std;

TEST(ExtremeValueTheory, FitsExponentialTailAndExtrapolatesVaR) {
    mt19937_64 generator(937);
    exponential_distribution<double> exponential(1.0 / 0.02);
    vector<double> losses;
    losses.reserve(10000);
    for (size_t i = 0; i < 10000; ++i) {
        losses.push_back(exponential(generator));
    }

    const GeneralizedParetoFit fit =
        ExtremeValueTheory::fit(losses, 0.04, 100);
    EXPECT_TRUE(fit.converged);
    EXPECT_GT(fit.iterations, 0u);
    EXPECT_LT(fit.iterations, 3000u);
    EXPECT_GE(fit.tailObservations, 100u);
    EXPECT_GT(fit.scale, 0.0);
    EXPECT_NEAR(fit.shape, 0.0, 0.15);
    const double valueAtRisk =
        ExtremeValueTheory::valueAtRisk(fit, 0.995);
    const double conditionalValueAtRisk =
        ExtremeValueTheory::conditionalValueAtRisk(fit, 0.995);
    EXPECT_GT(valueAtRisk, fit.threshold);
    EXPECT_GT(conditionalValueAtRisk, valueAtRisk);
}

TEST(ExtremeValueTheory, RejectsTooFewTailLossesAndInvalidExtrapolation) {
    EXPECT_THROW(ExtremeValueTheory::fit({1.0, 2.0, 3.0}, 1.0, 3),
                 domain_error);
    EXPECT_THROW(ExtremeValueTheory::fit({1.0, 2.0}, 0.0, 0),
                 invalid_argument);

    const GeneralizedParetoFit fit{2.0, 0.1, 1.0, 0.1, 10, 100};
    EXPECT_THROW(ExtremeValueTheory::valueAtRisk(fit, 0.8), domain_error);
    EXPECT_THROW(ExtremeValueTheory::valueAtRisk(fit, 1.0), invalid_argument);
    EXPECT_THROW(ExtremeValueTheory::conditionalValueAtRisk(
                     {2.0, 1.2, 1.0, 0.1, 10, 100}, 0.995),
                 domain_error);
}

TEST(ExtremeValueTheory, SupportsThresholdsBelowEveryObservedLoss) {
    mt19937_64 generator(42);
    exponential_distribution<double> exponential(2.0);
    vector<double> losses;
    losses.reserve(1000);
    for (size_t i = 0; i < 1000; ++i) {
        losses.push_back(exponential(generator));
    }

    const GeneralizedParetoFit fit =
        ExtremeValueTheory::fit(losses, -1.0, 100);
    EXPECT_DOUBLE_EQ(fit.exceedanceProbability, 1.0);
    EXPECT_GT(ExtremeValueTheory::valueAtRisk(fit, 0.99), -1.0);
}

TEST(ExtremeValueTheory, BoundPinnedFitIsNotConverged) {
    const auto fit = ExtremeValueTheory::fit(vector<double>(40, 1.0), 0);
    EXPECT_NEAR(fit.shape, -0.49, 1e-7);
    EXPECT_FALSE(fit.converged);
    EXPECT_GT(fit.iterations, 0u);
}

TEST(ExtremeValueTheory, AcceptsSameConfidenceFormatsAsRiskMetrics) {
    const GeneralizedParetoFit fit{0, 0.1, 1, 1, 100, 100};
    EXPECT_DOUBLE_EQ(ExtremeValueTheory::valueAtRisk(fit, 95),
                     ExtremeValueTheory::valueAtRisk(fit, 0.95));
    EXPECT_DOUBLE_EQ(ExtremeValueTheory::conditionalValueAtRisk(fit, 95),
                     ExtremeValueTheory::conditionalValueAtRisk(fit, 0.95));
    EXPECT_THROW(ExtremeValueTheory::valueAtRisk(fit, 1.2), invalid_argument);
    EXPECT_THROW(ExtremeValueTheory::valueAtRisk(fit, 100), invalid_argument);
}
