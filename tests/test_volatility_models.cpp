#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

#include "qre/VolatilityModels.hpp"

using namespace qre;
using namespace std;

TEST(VolatilityModels, RollingVarianceUsesSampleWindows) {
    EXPECT_EQ(VolatilityModels::rollingVariance({1.0, 3.0, 5.0}, 2),
              (vector<double>{2.0, 2.0}));
    EXPECT_EQ(VolatilityModels::rollingVolatility({1.0, 3.0, 5.0}, 3),
              (vector<double>{2.0}));
    EXPECT_THROW(VolatilityModels::rollingVariance({1.0}, 2), invalid_argument);
}

TEST(VolatilityModels, EwmaRecursionAndForecastMatchHandCalculation) {
    const vector<double> variance =
        VolatilityModels::ewmaVariance({0.1, 0.2, -0.1}, 0.5, 0.04);

    ASSERT_EQ(variance.size(), 3u);
    EXPECT_NEAR(variance[0], 0.04, 1e-12);
    EXPECT_NEAR(variance[1], 0.025, 1e-12);
    EXPECT_NEAR(variance[2], 0.0325, 1e-12);

    const vector<double> forecast =
        VolatilityModels::ewmaForecast({0.1, 0.2, -0.1}, 3, 0.5, 0.04);
    EXPECT_EQ(forecast.size(), 3u);
    for (double value : forecast) {
        EXPECT_NEAR(value, 0.02125, 1e-12);
    }
}

TEST(VolatilityModels, ArchRecursionAndForecastMatchHandCalculation) {
    const ArchParameters parameters{0.01, 0.5};
    const vector<double> variance =
        VolatilityModels::archVariance({0.2, 0.1, -0.4}, parameters, 0.04);

    EXPECT_NEAR(variance[0], 0.04, 1e-12);
    EXPECT_NEAR(variance[1], 0.03, 1e-12);
    EXPECT_NEAR(variance[2], 0.015, 1e-12);

    const vector<double> forecast =
        VolatilityModels::archForecast({0.2, 0.1, -0.4}, 3, parameters);
    EXPECT_NEAR(forecast[0], 0.09, 1e-12);
    EXPECT_NEAR(forecast[1], 0.055, 1e-12);
    EXPECT_NEAR(forecast[2], 0.0375, 1e-12);
}

TEST(VolatilityModels, GarchRecursionForecastAndLongRunVariance) {
    const GarchParameters parameters{0.01, 0.2, 0.7};
    const vector<double> variance =
        VolatilityModels::garchVariance({0.2, 0.1, -0.4}, parameters, 0.04);

    EXPECT_NEAR(variance[0], 0.04, 1e-12);
    EXPECT_NEAR(variance[1], 0.046, 1e-12);
    EXPECT_NEAR(variance[2], 0.0442, 1e-12);
    EXPECT_NEAR(VolatilityModels::garchLongRunVariance(parameters), 0.1, 1e-12);

    const vector<double> forecast =
        VolatilityModels::garchForecast({0.2, 0.1, -0.4}, 2, parameters, 0.04);
    EXPECT_NEAR(forecast[0], 0.07294, 1e-12);
    EXPECT_NEAR(forecast[1], 0.075646, 1e-12);
    EXPECT_THROW(VolatilityModels::garchLongRunVariance({0.01, 0.2, 0.8}),
                 invalid_argument);
}

TEST(VolatilityModels, FitsSimulatedGarchParameters) {
    constexpr size_t observationCount = 12000;
    const GarchParameters actual{0.000002, 0.08, 0.90};
    const double longRunVariance =
        VolatilityModels::garchLongRunVariance(actual);

    mt19937 generator(1701);
    normal_distribution<double> standardNormal(0.0, 1.0);
    vector<double> returns;
    returns.reserve(observationCount);
    double variance = longRunVariance;
    for (size_t i = 0; i < observationCount; ++i) {
        const double value = sqrt(variance) * standardNormal(generator);
        returns.push_back(value);
        variance = actual.omega + actual.alpha * value * value +
                   actual.beta * variance;
    }

    const GarchFit fit = VolatilityModels::fitGarch(returns, 1800, 1e-7);
    EXPECT_TRUE(fit.converged);
    EXPECT_NEAR(fit.parameters.omega, actual.omega, actual.omega * 0.35);
    EXPECT_NEAR(fit.parameters.alpha, actual.alpha, 0.05);
    EXPECT_NEAR(fit.parameters.beta, actual.beta, 0.05);
}

TEST(VolatilityModels, RejectsInvalidModelInputs) {
    EXPECT_THROW(VolatilityModels::ewmaVariance({0.1}, 1.0, 0.01),
                 invalid_argument);
    EXPECT_THROW(VolatilityModels::archVariance(
                     {0.1, 0.2}, {0.01, 1.0}, 0.01),
                 invalid_argument);
    EXPECT_THROW(VolatilityModels::garchVariance(
                     {0.1, 0.2}, {0.01, 0.5, 0.5}, 0.01),
                 invalid_argument);
    EXPECT_THROW(VolatilityModels::garchForecast(
                     {0.1, 0.2}, 0, {0.01, 0.1, 0.8}),
                 invalid_argument);
    EXPECT_THROW(VolatilityModels::fitGarch({0.1, 0.1}), domain_error);
}
