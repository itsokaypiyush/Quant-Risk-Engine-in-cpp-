#pragma once

#include <array>
#include <cstddef>
#include <vector>

using namespace std;

namespace qre {

struct TwoStateHmmParameters {
    array<double, 2> initialProbabilities{0.5, 0.5};
    array<array<double, 2>, 2> transitionProbabilities{{
        {{0.95, 0.05}}, {{0.05, 0.95}}}};
    array<double, 2> means{0.0, 0.0};
    array<double, 2> variances{1.0, 1.0};
};

struct HmmFit {
    TwoStateHmmParameters parameters;
    double logLikelihood{0.0};
    size_t iterations{0};
    bool converged{false};
};

class HiddenMarkovModel {
public:
    // Fits a two-state Gaussian HMM using multi-start Baum-Welch.
    static HmmFit fit(const vector<double>& observations,
                      size_t maxIterations = 500,
                      double tolerance = 1e-6);

    // Returns P(state_t | observations through t), without future data.
    static vector<array<double, 2>> filter(
        const vector<double>& observations,
        const TwoStateHmmParameters& parameters);
};

}  // namespace qre
