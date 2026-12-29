#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace qre {

struct MonteCarloResult {
    // Dimensions are path, time step, and asset. Empty if storePaths is false.
    std::vector<std::vector<std::vector<double>>> paths;
    // Weighted returns are summed by default, or compounded with rebalancing.
    std::vector<double> portfolioReturns;
    double valueAtRisk{0.0};
    double conditionalValueAtRisk{0.0};
};

class MonteCarlo {
public:
    // Simulates multivariate-normal returns with a fixed seed. Covariance must
    // be symmetric and positive semidefinite. Weights are portfolio exposures.
    static MonteCarloResult simulate(
        const std::vector<double>& meanReturns,
        const std::vector<std::vector<double>>& covariance,
        const std::vector<double>& weights,
        std::size_t pathCount,
        std::size_t horizon,
        std::uint64_t seed,
        double confidence = 0.95,
        bool storePaths = true,
        bool compound = false);
};

}  // namespace qre
