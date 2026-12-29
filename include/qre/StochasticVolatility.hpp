#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace qre {

struct HestonParameters {
    double drift{0.0};
    double meanReversion{0.0};
    double longRunVariance{0.0};
    double volatilityOfVariance{0.0};
    double returnVarianceCorrelation{0.0};
    double initialVariance{0.0};
};

struct HestonSimulation {
    // Dimensions are path and time step; returns are decimal simple returns.
    std::vector<std::vector<double>> returns;
    // Non-negative effective variances used to generate each period's return.
    std::vector<std::vector<double>> variances;
};

class StochasticVolatility {
public:
    // Euler simulation with full truncation for the variance process.
    static HestonSimulation simulateHeston(
        const HestonParameters& parameters,
        std::size_t pathCount,
        std::size_t horizon,
        double timeStep,
        std::uint64_t seed);
};

}  // namespace qre
