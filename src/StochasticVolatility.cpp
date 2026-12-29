#include "qre/StochasticVolatility.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

using namespace std;

namespace qre {
namespace {

void validateParameters(const HestonParameters& parameters) {
    if (!isfinite(parameters.drift) ||
        !isfinite(parameters.meanReversion) ||
        parameters.meanReversion < 0.0 ||
        !isfinite(parameters.longRunVariance) ||
        parameters.longRunVariance < 0.0 ||
        !isfinite(parameters.volatilityOfVariance) ||
        parameters.volatilityOfVariance < 0.0 ||
        !isfinite(parameters.returnVarianceCorrelation) ||
        parameters.returnVarianceCorrelation < -1.0 ||
        parameters.returnVarianceCorrelation > 1.0 ||
        !isfinite(parameters.initialVariance) ||
        parameters.initialVariance < 0.0) {
        throw invalid_argument("invalid Heston parameters");
    }
}

}  // namespace

HestonSimulation StochasticVolatility::simulateHeston(
    const HestonParameters& parameters,
    size_t pathCount,
    size_t horizon,
    double timeStep,
    uint64_t seed) {
    validateParameters(parameters);
    if (pathCount == 0 || horizon == 0) {
        throw invalid_argument("path count and horizon must be positive");
    }
    if (!isfinite(timeStep) || timeStep <= 0.0) {
        throw invalid_argument("time step must be finite and positive");
    }

    mt19937_64 generator(seed);
    normal_distribution<double> standardNormal(0.0, 1.0);
    HestonSimulation result;
    result.returns.assign(pathCount, vector<double>(horizon, 0.0));
    result.variances.assign(pathCount, vector<double>(horizon, 0.0));

    const double orthogonalScale =
        sqrt(max(0.0, 1.0 -
                           parameters.returnVarianceCorrelation *
                               parameters.returnVarianceCorrelation));
    const double sqrtTimeStep = sqrt(timeStep);
    for (size_t path = 0; path < pathCount; ++path) {
        double varianceState = parameters.initialVariance;
        for (size_t time = 0; time < horizon; ++time) {
            const double effectiveVariance = max(varianceState, 0.0);
            const double varianceShock = standardNormal(generator);
            const double independentReturnShock =
                standardNormal(generator);
            const double returnShock =
                parameters.returnVarianceCorrelation * varianceShock +
                orthogonalScale * independentReturnShock;
            const double diffusion =
                sqrt(effectiveVariance) * sqrtTimeStep;
            const double logReturn =
                (parameters.drift - 0.5 * effectiveVariance) * timeStep +
                diffusion * returnShock;
            const double simpleReturn = expm1(logReturn);
            if (!isfinite(simpleReturn)) {
                throw overflow_error("simulated Heston return overflow");
            }
            result.returns[path][time] = simpleReturn;
            result.variances[path][time] = effectiveVariance;

            varianceState +=
                parameters.meanReversion *
                    (parameters.longRunVariance - effectiveVariance) *
                    timeStep +
                parameters.volatilityOfVariance * diffusion * varianceShock;
            if (!isfinite(varianceState)) {
                throw overflow_error("simulated Heston variance overflow");
            }
        }
    }
    return result;
}

}  // namespace qre
