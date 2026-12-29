#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

#include "qre/HiddenMarkovModel.hpp"

using namespace qre;
using namespace std;

TEST(HiddenMarkovModel, BaumWelchFindsTwoGaussianRegimes) {
    mt19937_64 generator(7643);
    normal_distribution<double> calm(-0.02, 0.01);
    normal_distribution<double> turbulent(0.025, 0.025);
    bernoulli_distribution switches(0.04);
    vector<double> observations;
    observations.reserve(4000);
    size_t state = 0;
    for (size_t time = 0; time < 4000; ++time) {
        if (switches(generator)) {
            state = 1 - state;
        }
        observations.push_back(state == 0 ? calm(generator)
                                         : turbulent(generator));
    }

    const HmmFit fit = HiddenMarkovModel::fit(observations);
    EXPECT_TRUE(fit.converged);
    EXPECT_TRUE(isfinite(fit.logLikelihood));
    const auto means = fit.parameters.means;
    EXPECT_NEAR(min(means[0], means[1]), -0.02, 0.012);
    EXPECT_NEAR(max(means[0], means[1]), 0.025, 0.015);
    for (const auto& row : fit.parameters.transitionProbabilities) {
        EXPECT_NEAR(row[0] + row[1], 1.0, 1e-10);
    }

    const vector<array<double, 2>> filtered =
        HiddenMarkovModel::filter(observations, fit.parameters);
    ASSERT_EQ(filtered.size(), observations.size());
    for (const auto& probabilities : filtered) {
        EXPECT_NEAR(probabilities[0] + probabilities[1], 1.0, 1e-12);
        EXPECT_GE(probabilities[0], 0.0);
        EXPECT_GE(probabilities[1], 0.0);
    }
}

TEST(HiddenMarkovModel, FilteredProbabilitiesDoNotUseFutureObservations) {
    TwoStateHmmParameters parameters;
    parameters.means = {-0.01, 0.02};
    parameters.variances = {0.0001, 0.001};
    const vector<double> prefix{-0.012, -0.008, 0.025};
    vector<double> extended = prefix;
    extended.push_back(0.5);

    const auto prefixProbabilities =
        HiddenMarkovModel::filter(prefix, parameters);
    const auto extendedProbabilities =
        HiddenMarkovModel::filter(extended, parameters);
    for (size_t time = 0; time < prefix.size(); ++time) {
        EXPECT_EQ(prefixProbabilities[time], extendedProbabilities[time]);
    }
}

TEST(HiddenMarkovModel, RejectsDegenerateOrInvalidInputs) {
    EXPECT_THROW(HiddenMarkovModel::fit({0.1}), invalid_argument);
    EXPECT_THROW(HiddenMarkovModel::fit({0.1, 0.1}), domain_error);
    TwoStateHmmParameters invalid;
    invalid.variances[0] = 0.0;
    EXPECT_THROW(HiddenMarkovModel::filter({0.1}, invalid), invalid_argument);
}

TEST(HiddenMarkovModel, OrdersFitByVarianceWithoutChangingLikelihood) {
    const vector<double> observations{-5, -3, -6, -4, 3, 3.1, 2.9, 3.2, 3.1,
                                      -4, -6, 3, 3.1, 2.9, 3, 3.1};
    const auto fit = HiddenMarkovModel::fit(observations);
    const auto& p = fit.parameters;
    EXPECT_LE(p.variances[0], p.variances[1]);

    // Independently sum forward densities with the returned state labels.
    auto prior = p.initialProbabilities;
    double likelihood = 0;
    for (double x : observations) {
        array<double, 2> mass{};
        for (size_t i = 0; i < 2; ++i) {
            const double d = x - p.means[i];
            const double v = p.variances[i];
            mass[i] = prior[i] * exp(-d * d / (2 * v)) / sqrt(2 * acos(-1.0) * v);
        }
        const double scale = mass[0] + mass[1];
        likelihood += log(scale);
        for (size_t i = 0; i < 2; ++i) {
            prior[i] = (mass[0] * p.transitionProbabilities[0][i] +
                        mass[1] * p.transitionProbabilities[1][i]) / scale;
        }
    }
    EXPECT_NEAR(likelihood, fit.logLikelihood, 1e-10);

    TwoStateHmmParameters reversed;
    reversed.variances = {4.0, 0.01};
    EXPECT_GT(HiddenMarkovModel::filter({3.0}, reversed).front()[0], 0.99);
}
