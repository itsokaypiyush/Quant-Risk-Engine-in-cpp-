#include "qre/ExtremeValueTheory.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace std;

namespace qre {
namespace {

constexpr double kMinimumShape = -0.49;
constexpr double kMaximumShape = 2.0;

struct Vertex {
    array<double, 2> point;
    double objective;
};

double negativeLogLikelihood(const vector<double>& excesses,
                             const array<double, 2>& point) {
    const double shape = point[0];
    const double logScale = point[1];
    if (!isfinite(shape) || shape <= kMinimumShape ||
        shape >= kMaximumShape || !isfinite(logScale) ||
        logScale < -700.0 || logScale > 700.0) {
        return numeric_limits<double>::infinity();
    }

    const double scale = exp(logScale);
    long double logLikelihood = 0.0L;
    for (double excess : excesses) {
        const double support = 1.0 + shape * excess / scale;
        if (support <= 0.0 || !isfinite(support)) {
            return numeric_limits<double>::infinity();
        }
        const double logTerm =
            abs(shape) < 1e-7 ? excess / scale
                              : log1p(shape * excess / scale) / shape;
        logLikelihood += logTerm;
    }
    const long double objective =
        static_cast<long double>(excesses.size()) * logScale +
        (1.0L + static_cast<long double>(point[0])) * logLikelihood;
    const double result = static_cast<double>(objective);
    return isfinite(result) ? result : numeric_limits<double>::infinity();
}

struct Optimization {
    Vertex best;
    bool converged;
    size_t iterations;
};

Optimization optimizeStart(const vector<double>& excesses,
                     const array<double, 2>& start) {
    array<Vertex, 3> simplex{{
        {start, negativeLogLikelihood(excesses, start)},
        {{start[0] + 0.12, start[1]},
         negativeLogLikelihood(excesses, {start[0] + 0.12, start[1]})},
        {{start[0], start[1] + 0.2},
         negativeLogLikelihood(excesses, {start[0], start[1] + 0.2})}}};

    constexpr size_t limit = 3000;
    size_t iteration = 0;
    for (; iteration < limit; ++iteration) {
        sort(simplex.begin(), simplex.end(),
             [](const Vertex& left, const Vertex& right) {
                 return left.objective < right.objective;
             });
        const double objectiveSpread =
            abs(simplex[2].objective - simplex[0].objective);
        double coordinateSpread = 0.0;
        for (size_t vertex = 1; vertex < simplex.size(); ++vertex) {
            for (size_t coordinate = 0; coordinate < 2; ++coordinate) {
                coordinateSpread =
                    max(coordinateSpread,
                        abs(simplex[vertex].point[coordinate] -
                            simplex[0].point[coordinate]));
            }
        }
        if (objectiveSpread <= 1e-10 * (1.0 + abs(simplex[0].objective)) &&
            coordinateSpread <= 1e-7) {
            break;
        }

        const array<double, 2> centroid{
            (simplex[0].point[0] + simplex[1].point[0]) / 2.0,
            (simplex[0].point[1] + simplex[1].point[1]) / 2.0};
        const auto combine = [](const array<double, 2>& center,
                                const array<double, 2>& point,
                                double factor) {
            return array<double, 2>{
                center[0] + factor * (point[0] - center[0]),
                center[1] + factor * (point[1] - center[1])};
        };
        const array<double, 2> reflected =
            combine(centroid, simplex[2].point, -1.0);
        const double reflectedObjective =
            negativeLogLikelihood(excesses, reflected);
        if (reflectedObjective < simplex[0].objective) {
            const array<double, 2> expanded =
                combine(centroid, reflected, 2.0);
            const double expandedObjective =
                negativeLogLikelihood(excesses, expanded);
            simplex[2] = expandedObjective < reflectedObjective
                             ? Vertex{expanded, expandedObjective}
                             : Vertex{reflected, reflectedObjective};
        } else if (reflectedObjective < simplex[1].objective) {
            simplex[2] = {reflected, reflectedObjective};
        } else {
            const bool outside =
                reflectedObjective < simplex[2].objective;
            const array<double, 2> contracted =
                outside ? combine(centroid, reflected, 0.5)
                        : combine(centroid, simplex[2].point, 0.5);
            const double contractedObjective =
                negativeLogLikelihood(excesses, contracted);
            const double comparison =
                outside ? reflectedObjective : simplex[2].objective;
            if (contractedObjective < comparison) {
                simplex[2] = {contracted, contractedObjective};
            } else {
                for (size_t vertex = 1; vertex < simplex.size(); ++vertex) {
                    simplex[vertex].point[0] =
                        simplex[0].point[0] +
                        0.5 * (simplex[vertex].point[0] -
                               simplex[0].point[0]);
                    simplex[vertex].point[1] =
                        simplex[0].point[1] +
                        0.5 * (simplex[vertex].point[1] -
                               simplex[0].point[1]);
                    simplex[vertex].objective = negativeLogLikelihood(
                        excesses, simplex[vertex].point);
                }
            }
        }
    }

    sort(simplex.begin(), simplex.end(),
         [](const Vertex& left, const Vertex& right) {
             return left.objective < right.objective;
         });
    const double shape = simplex[0].point[0];
    const bool interior = shape > kMinimumShape + 1e-7 &&
                          shape < kMaximumShape - 1e-7;
    return {simplex[0], iteration < limit && interior, iteration};
}

void validateFit(const GeneralizedParetoFit& fit) {
    if (!isfinite(fit.threshold) || !isfinite(fit.shape) ||
        !isfinite(fit.scale) || fit.scale <= 0.0 ||
        !isfinite(fit.exceedanceProbability) ||
        fit.exceedanceProbability <= 0.0 ||
        fit.exceedanceProbability > 1.0 ||
        fit.tailObservations == 0 ||
        fit.totalObservations < fit.tailObservations) {
        throw invalid_argument("invalid Generalized Pareto fit");
    }
}

void validateConfidence(double confidence) {
    if (!isfinite(confidence) || confidence <= 0.0 || confidence >= 1.0) {
        throw invalid_argument("confidence must be between 0 and 1");
    }
}

double tailQuantile(const GeneralizedParetoFit& fit, double confidence) {
    validateFit(fit);
    validateConfidence(confidence);
    const double tailProbability = 1.0 - confidence;
    if (tailProbability >= fit.exceedanceProbability) {
        throw domain_error(
            "confidence quantile must be beyond the fitted threshold");
    }

    const double probabilityRatio =
        fit.exceedanceProbability / tailProbability;
    double excess = 0.0;
    if (abs(fit.shape) < 1e-7) {
        excess = fit.scale * log(probabilityRatio);
    } else {
        excess = fit.scale / fit.shape *
                 (pow(probabilityRatio, fit.shape) - 1.0);
    }
    const double quantile = fit.threshold + excess;
    if (!isfinite(quantile) || quantile < fit.threshold) {
        throw overflow_error("GPD VaR is outside the representable range");
    }
    return quantile;
}

}  // namespace

GeneralizedParetoFit ExtremeValueTheory::fit(
    const vector<double>& losses,
    double threshold,
    size_t minTailObservations) {
    if (losses.empty()) {
        throw invalid_argument("loss observations cannot be empty");
    }
    if (!isfinite(threshold)) {
        throw invalid_argument("threshold must be finite");
    }
    if (minTailObservations == 0) {
        throw invalid_argument("minimum tail observations must be positive");
    }

    vector<double> excesses;
    excesses.reserve(losses.size());
    long double excessSum = 0.0L;
    for (double loss : losses) {
        if (!isfinite(loss)) {
            throw invalid_argument("loss observations must be finite");
        }
        if (loss > threshold) {
            const double excess = loss - threshold;
            if (!isfinite(excess)) {
                throw overflow_error("loss exceedance overflow");
            }
            excesses.push_back(excess);
            excessSum += static_cast<long double>(excess);
        }
    }
    if (excesses.size() < minTailObservations) {
        throw domain_error("too few losses exceed the EVT threshold");
    }

    const double meanExcess =
        static_cast<double>(excessSum /
                            static_cast<long double>(excesses.size()));
    if (!isfinite(meanExcess) || meanExcess <= 0.0) {
        throw domain_error("tail exceedances must have a positive mean");
    }

    Optimization selected{};
    selected.best.objective = numeric_limits<double>::infinity();
    for (double shapeStart : {-0.2, 0.0, 0.2, 0.5, 0.8}) {
        const double scaleStart =
            max(meanExcess * (1.0 - min(shapeStart, 0.8)), meanExcess * 0.1);
        const Optimization candidate = optimizeStart(
            excesses, {shapeStart, log(scaleStart)});
        if (candidate.best.objective < selected.best.objective) {
            selected = candidate;
        }
    }
    const Vertex& best = selected.best;
    if (!isfinite(best.objective)) {
        throw domain_error("GPD maximum-likelihood fit failed");
    }

    return {threshold, best.point[0], exp(best.point[1]),
            static_cast<double>(excesses.size()) /
                static_cast<double>(losses.size()),
            excesses.size(), losses.size(), selected.converged, selected.iterations};
}

double ExtremeValueTheory::valueAtRisk(const GeneralizedParetoFit& fit,
                                       double confidence) {
    return tailQuantile(fit, confidence);
}

double ExtremeValueTheory::conditionalValueAtRisk(
    const GeneralizedParetoFit& fit,
    double confidence) {
    const double valueAtRisk = tailQuantile(fit, confidence);
    if (fit.shape >= 1.0) {
        throw domain_error(
            "GPD conditional VaR is undefined for shape >= 1");
    }
    const double expectedExcess =
        (fit.scale + fit.shape * (valueAtRisk - fit.threshold)) /
        (1.0 - fit.shape);
    const double result = valueAtRisk + expectedExcess;
    if (!isfinite(result)) {
        throw overflow_error("GPD conditional VaR is outside the representable range");
    }
    return result;
}

}  // namespace qre
