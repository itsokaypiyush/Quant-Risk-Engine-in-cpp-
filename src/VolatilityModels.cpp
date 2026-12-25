#include "qre/VolatilityModels.hpp"

#include <bits/stdc++.h>

using namespace std;

namespace qre {
namespace {

void validateReturns(const vector<double>& returns, size_t minimumSize) {
    if (returns.size() < minimumSize) {
        throw invalid_argument("not enough return observations");
    }
    for (double value : returns) {
        if (!isfinite(value)) {
            throw invalid_argument("returns must be finite");
        }
    }
}

double sampleVariance(const vector<double>& values,
                      size_t begin,
                      size_t count) {
    long double sum = 0.0L;
    for (size_t i = begin; i < begin + count; ++i) {
        sum += static_cast<long double>(values[i]);
    }
    const long double mean = sum / static_cast<long double>(count);

    long double squaredDeviations = 0.0L;
    for (size_t i = begin; i < begin + count; ++i) {
        const long double deviation =
            static_cast<long double>(values[i]) - mean;
        squaredDeviations += deviation * deviation;
    }
    return static_cast<double>(
        squaredDeviations / static_cast<long double>(count - 1));
}

void validateLambda(double lambda) {
    if (!isfinite(lambda) || lambda <= 0.0 || lambda >= 1.0) {
        throw invalid_argument("EWMA lambda must be between 0 and 1");
    }
}

void validateInitialVariance(double initialVariance) {
    if (!isfinite(initialVariance) || initialVariance < 0.0) {
        throw invalid_argument("initial variance must be finite and non-negative");
    }
}

void validateArchParameters(const ArchParameters& parameters) {
    if (!isfinite(parameters.omega) || parameters.omega <= 0.0 ||
        !isfinite(parameters.alpha) || parameters.alpha < 0.0 ||
        parameters.alpha >= 1.0) {
        throw invalid_argument(
            "ARCH parameters require omega > 0 and 0 <= alpha < 1");
    }
}

void validateGarchParameters(const GarchParameters& parameters) {
    if (!isfinite(parameters.omega) || parameters.omega <= 0.0 ||
        !isfinite(parameters.alpha) || parameters.alpha < 0.0 ||
        !isfinite(parameters.beta) || parameters.beta < 0.0 ||
        parameters.alpha + parameters.beta >= 1.0) {
        throw invalid_argument(
            "GARCH parameters require omega > 0, alpha and beta >= 0, and alpha + beta < 1");
    }
}

struct SimplexVertex {
    array<double, 3> point;
    double objective;
};

double logistic(double value) {
    if (value >= 0.0) {
        const double exponential = exp(-value);
        return 1.0 / (1.0 + exponential);
    }
    const double exponential = exp(value);
    return exponential / (1.0 + exponential);
}

double logit(double probability) {
    return log(probability / (1.0 - probability));
}

GarchParameters decodeGarchParameters(const array<double, 3>& point,
                                      double varianceScale) {
    const double omegaRatio = exp(point[0]);
    const double alpha = (1.0 - 1e-6) * logistic(point[1]);
    const double remainingPersistence = 1.0 - alpha - 1e-6;
    const double beta = remainingPersistence * logistic(point[2]);
    return {varianceScale * omegaRatio, alpha, beta};
}

double garchNegativeLogLikelihood(const vector<double>& returns,
                                 const array<double, 3>& point,
                                 double varianceScale) {
    const GarchParameters parameters =
        decodeGarchParameters(point, varianceScale);
    const double persistence = parameters.alpha + parameters.beta;
    if (!isfinite(parameters.omega) || parameters.omega <= 0.0 ||
        persistence >= 1.0) {
        return numeric_limits<double>::infinity();
    }

    double variance = parameters.omega / (1.0 - persistence);
    if (!isfinite(variance) || variance <= 0.0) {
        return numeric_limits<double>::infinity();
    }

    long double negativeLogLikelihood = 0.0L;
    for (size_t t = 0; t < returns.size(); ++t) {
        const long double value = static_cast<long double>(returns[t]);
        negativeLogLikelihood +=
            0.5L * (log(variance) + value * value / variance);
        if (t + 1 < returns.size()) {
            variance = parameters.omega +
                       parameters.alpha * returns[t] * returns[t] +
                       parameters.beta * variance;
            if (!isfinite(variance) || variance <= 0.0) {
                return numeric_limits<double>::infinity();
            }
        }
    }
    const double result = static_cast<double>(negativeLogLikelihood);
    return isfinite(result) ? result : numeric_limits<double>::infinity();
}

GarchFit optimizeGarchStart(const vector<double>& returns,
                            double varianceScale,
                            const array<double, 3>& startingPoint,
                            size_t maxIterations,
                            double tolerance) {
    constexpr size_t kDimensions = 3;
    array<SimplexVertex, kDimensions + 1> simplex{};
    const array<double, kDimensions> step{0.6, 0.7, 0.7};
    size_t evaluations = 0;

    simplex[0] = {startingPoint,
                  garchNegativeLogLikelihood(returns, startingPoint,
                                             varianceScale)};
    ++evaluations;
    for (size_t dimension = 0; dimension < kDimensions; ++dimension) {
        array<double, kDimensions> point = startingPoint;
        point[dimension] += step[dimension];
        simplex[dimension + 1] = {
            point, garchNegativeLogLikelihood(returns, point, varianceScale)};
        ++evaluations;
    }

    size_t iterations = 0;
    bool converged = false;
    for (; iterations < maxIterations; ++iterations) {
        sort(simplex.begin(), simplex.end(),
             [](const SimplexVertex& left, const SimplexVertex& right) {
                 return left.objective < right.objective;
             });

        double objectiveSpread = 0.0;
        double coordinateSpread = 0.0;
        for (size_t vertex = 1; vertex < simplex.size(); ++vertex) {
            objectiveSpread = max(
                objectiveSpread,
                abs(simplex[vertex].objective - simplex[0].objective));
            for (size_t dimension = 0; dimension < kDimensions; ++dimension) {
                coordinateSpread = max(
                    coordinateSpread,
                    abs(simplex[vertex].point[dimension] -
                        simplex[0].point[dimension]));
            }
        }
        if (objectiveSpread <= tolerance *
                                  (1.0 + abs(simplex[0].objective)) &&
            coordinateSpread <= sqrt(tolerance)) {
            converged = true;
            break;
        }

        array<double, kDimensions> centroid{};
        for (size_t vertex = 0; vertex < kDimensions; ++vertex) {
            for (size_t dimension = 0; dimension < kDimensions; ++dimension) {
                centroid[dimension] +=
                    simplex[vertex].point[dimension] /
                    static_cast<double>(kDimensions);
            }
        }

        const auto evaluate = [&](const array<double, kDimensions>& point) {
            ++evaluations;
            return garchNegativeLogLikelihood(returns, point, varianceScale);
        };
        const auto combine = [](const array<double, kDimensions>& center,
                                const array<double, kDimensions>& point,
                                double factor) {
            array<double, kDimensions> result{};
            for (size_t dimension = 0; dimension < kDimensions; ++dimension) {
                result[dimension] =
                    center[dimension] +
                    factor * (point[dimension] - center[dimension]);
            }
            return result;
        };

        const array<double, kDimensions> reflected =
            combine(centroid, simplex[kDimensions].point, -1.0);
        const double reflectedObjective = evaluate(reflected);

        if (reflectedObjective < simplex[0].objective) {
            const array<double, kDimensions> expanded =
                combine(centroid, reflected, 2.0);
            const double expandedObjective = evaluate(expanded);
            simplex[kDimensions] =
                expandedObjective < reflectedObjective
                    ? SimplexVertex{expanded, expandedObjective}
                    : SimplexVertex{reflected, reflectedObjective};
        } else if (reflectedObjective < simplex[kDimensions - 1].objective) {
            simplex[kDimensions] = {reflected, reflectedObjective};
        } else {
            const bool outside =
                reflectedObjective < simplex[kDimensions].objective;
            const array<double, kDimensions> contracted =
                outside
                    ? combine(centroid, reflected, 0.5)
                    : combine(centroid, simplex[kDimensions].point, 0.5);
            const double contractedObjective = evaluate(contracted);
            const double comparison =
                outside ? reflectedObjective
                        : simplex[kDimensions].objective;
            if (contractedObjective < comparison) {
                simplex[kDimensions] = {contracted, contractedObjective};
            } else {
                for (size_t vertex = 1; vertex < simplex.size(); ++vertex) {
                    for (size_t dimension = 0; dimension < kDimensions;
                         ++dimension) {
                        simplex[vertex].point[dimension] =
                            simplex[0].point[dimension] +
                            0.5 * (simplex[vertex].point[dimension] -
                                   simplex[0].point[dimension]);
                    }
                    simplex[vertex].objective =
                        evaluate(simplex[vertex].point);
                }
            }
        }
    }

    sort(simplex.begin(), simplex.end(),
         [](const SimplexVertex& left, const SimplexVertex& right) {
             return left.objective < right.objective;
         });
    const double objective = simplex[0].objective;
    const double logLikelihood =
        -objective -
        0.5 * static_cast<double>(returns.size()) * log(2.0 * acos(-1.0));
    return {decodeGarchParameters(simplex[0].point, varianceScale),
            logLikelihood, min(maxIterations, iterations), converged};
}

} // namespace

vector<double> VolatilityModels::rollingVariance(
    const vector<double>& returns,
    size_t window) {
    if (window < 2) {
        throw invalid_argument("rolling window must contain at least two returns");
    }
    validateReturns(returns, window);

    vector<double> result;
    result.reserve(returns.size() - window + 1);
    for (size_t end = window; end <= returns.size(); ++end) {
        result.push_back(sampleVariance(returns, end - window, window));
    }
    return result;
}

vector<double> VolatilityModels::rollingVolatility(
    const vector<double>& returns,
    size_t window) {
    vector<double> result = rollingVariance(returns, window);
    for (double& variance : result) {
        variance = sqrt(variance);
    }
    return result;
}

vector<double> VolatilityModels::ewmaVariance(
    const vector<double>& returns,
    double lambda) {
    validateReturns(returns, 2);
    return ewmaVariance(returns, lambda,
                        sampleVariance(returns, 0, returns.size()));
}

vector<double> VolatilityModels::ewmaVariance(
    const vector<double>& returns,
    double lambda,
    double initialVariance) {
    validateReturns(returns, 1);
    validateLambda(lambda);
    validateInitialVariance(initialVariance);

    vector<double> result(returns.size(), initialVariance);
    for (size_t t = 1; t < returns.size(); ++t) {
        result[t] = lambda * result[t - 1] +
                    (1.0 - lambda) * returns[t - 1] * returns[t - 1];
    }
    return result;
}

vector<double> VolatilityModels::ewmaForecast(
    const vector<double>& returns,
    size_t horizon,
    double lambda) {
    validateReturns(returns, 2);
    return ewmaForecast(returns, horizon, lambda,
                        sampleVariance(returns, 0, returns.size()));
}

vector<double> VolatilityModels::ewmaForecast(
    const vector<double>& returns,
    size_t horizon,
    double lambda,
    double initialVariance) {
    validateReturns(returns, 1);
    validateLambda(lambda);
    validateInitialVariance(initialVariance);
    if (horizon == 0) {
        throw invalid_argument("forecast horizon must be positive");
    }

    const vector<double> filtered =
        ewmaVariance(returns, lambda, initialVariance);
    const double nextVariance =
        lambda * filtered.back() +
        (1.0 - lambda) * returns.back() * returns.back();
    return vector<double>(horizon, nextVariance);
}

vector<double> VolatilityModels::archVariance(
    const vector<double>& returns,
    const ArchParameters& parameters) {
    validateReturns(returns, 2);
    return archVariance(returns, parameters,
                        sampleVariance(returns, 0, returns.size()));
}

vector<double> VolatilityModels::archVariance(
    const vector<double>& returns,
    const ArchParameters& parameters,
    double initialVariance) {
    validateReturns(returns, 1);
    validateArchParameters(parameters);
    validateInitialVariance(initialVariance);

    vector<double> result(returns.size(), initialVariance);
    for (size_t t = 1; t < returns.size(); ++t) {
        result[t] = parameters.omega +
                    parameters.alpha * returns[t - 1] * returns[t - 1];
    }
    return result;
}

vector<double> VolatilityModels::archForecast(
    const vector<double>& returns,
    size_t horizon,
    const ArchParameters& parameters) {
    validateReturns(returns, 2);
    return archForecast(returns, horizon, parameters,
                        sampleVariance(returns, 0, returns.size()));
}

vector<double> VolatilityModels::archForecast(
    const vector<double>& returns,
    size_t horizon,
    const ArchParameters& parameters,
    double initialVariance) {
    validateReturns(returns, 1);
    validateArchParameters(parameters);
    validateInitialVariance(initialVariance);
    if (horizon == 0) {
        throw invalid_argument("forecast horizon must be positive");
    }

    vector<double> result(horizon, 0.0);
    result[0] = parameters.omega +
                parameters.alpha * returns.back() * returns.back();
    for (size_t step = 1; step < horizon; ++step) {
        result[step] = parameters.omega +
                       parameters.alpha * result[step - 1];
    }
    return result;
}

double VolatilityModels::garchLongRunVariance(
    const GarchParameters& parameters) {
    validateGarchParameters(parameters);
    return parameters.omega /
           (1.0 - parameters.alpha - parameters.beta);
}

vector<double> VolatilityModels::garchVariance(
    const vector<double>& returns,
    const GarchParameters& parameters) {
    validateReturns(returns, 2);
    return garchVariance(returns, parameters,
                        garchLongRunVariance(parameters));
}

vector<double> VolatilityModels::garchVariance(
    const vector<double>& returns,
    const GarchParameters& parameters,
    double initialVariance) {
    validateReturns(returns, 1);
    validateGarchParameters(parameters);
    validateInitialVariance(initialVariance);

    vector<double> result(returns.size(), initialVariance);
    for (size_t t = 1; t < returns.size(); ++t) {
        result[t] = parameters.omega +
                    parameters.alpha * returns[t - 1] * returns[t - 1] +
                    parameters.beta * result[t - 1];
        if (!isfinite(result[t])) {
            throw overflow_error("GARCH variance overflow");
        }
    }
    return result;
}

vector<double> VolatilityModels::garchForecast(
    const vector<double>& returns,
    size_t horizon,
    const GarchParameters& parameters) {
    validateReturns(returns, 2);
    return garchForecast(returns, horizon, parameters,
                        garchLongRunVariance(parameters));
}

vector<double> VolatilityModels::garchForecast(
    const vector<double>& returns,
    size_t horizon,
    const GarchParameters& parameters,
    double initialVariance) {
    validateReturns(returns, 1);
    validateGarchParameters(parameters);
    validateInitialVariance(initialVariance);
    if (horizon == 0) {
        throw invalid_argument("forecast horizon must be positive");
    }

    const vector<double> filtered =
        garchVariance(returns, parameters, initialVariance);
    vector<double> result(horizon, 0.0);
    result[0] = parameters.omega +
                parameters.alpha * returns.back() * returns.back() +
                parameters.beta * filtered.back();
    if (!isfinite(result[0])) {
        throw overflow_error("GARCH forecast variance overflow");
    }
    for (size_t step = 1; step < horizon; ++step) {
        result[step] = parameters.omega +
                       (parameters.alpha + parameters.beta) *
                           result[step - 1];
        if (!isfinite(result[step])) {
            throw overflow_error("GARCH forecast variance overflow");
        }
    }
    return result;
}

GarchFit VolatilityModels::fitGarch(const vector<double>& returns,
                                    size_t maxIterations,
                                    double tolerance) {
    validateReturns(returns, 2);
    if (maxIterations == 0) {
        throw invalid_argument("maximum iterations must be positive");
    }
    if (!isfinite(tolerance) || tolerance <= 0.0) {
        throw invalid_argument("optimizer tolerance must be finite and positive");
    }

    const double varianceScale = sampleVariance(returns, 0, returns.size());
    if (!isfinite(varianceScale) || varianceScale <= 0.0) {
        throw domain_error("GARCH fitting requires returns with positive variance");
    }

    GarchFit bestFit{};
    bestFit.logLikelihood = -numeric_limits<double>::infinity();
    size_t totalIterations = 0;
    bool anyConverged = false;
    const array<double, 3> alphaSeeds{0.04, 0.10, 0.18};
    const array<double, 3> persistenceSeeds{0.90, 0.95, 0.98};
    const double epsilon = 1e-6;

    for (double alphaSeed : alphaSeeds) {
        for (double persistenceSeed : persistenceSeeds) {
            const double betaSeed = persistenceSeed - alphaSeed;
            if (betaSeed <= 0.0) {
                continue;
            }
            const double alphaProbability = alphaSeed / (1.0 - epsilon);
            const double betaProbability =
                betaSeed / (1.0 - alphaSeed - epsilon);
            const array<double, 3> startingPoint{
                log(1.0 - persistenceSeed),
                logit(alphaProbability),
                logit(betaProbability)};
            GarchFit fit = optimizeGarchStart(
                returns, varianceScale, startingPoint, maxIterations, tolerance);
            totalIterations += fit.iterations;
            anyConverged = anyConverged || fit.converged;
            if (fit.logLikelihood > bestFit.logLikelihood) {
                bestFit = fit;
            }
        }
    }

    bestFit.iterations = totalIterations;
    bestFit.converged = anyConverged;
    return bestFit;
}

} // namespace qre
