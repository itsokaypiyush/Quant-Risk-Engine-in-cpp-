#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace std;

namespace qre {

struct MonteCarloResult {
    // Dimensions are path, time step, and asset.
    vector<vector<vector<double>>> paths;
    // Sum of weighted one-period returns over the simulated horizon.
    vector<double> portfolioReturns;
    double valueAtRisk{0.0};
    double conditionalValueAtRisk{0.0};
};

class MonteCarlo {
public:
    // Simulates multivariate-normal returns with a fixed seed. Covariance must
    // be symmetric and positive semidefinite. Weights are portfolio exposures.
    static MonteCarloResult simulate(
        const vector<double>& meanReturns,
        const vector<vector<double>>& covariance,
        const vector<double>& weights,
        size_t pathCount,
        size_t horizon,
        uint64_t seed,
        double confidence = 0.95);
};

}  // namespace qre
