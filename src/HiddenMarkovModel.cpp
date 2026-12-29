#include "qre/HiddenMarkovModel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace std;

namespace qre {
namespace {

constexpr size_t kStateCount = 2;
constexpr double kProbabilityFloor = 1e-12;

struct ForwardBackward {
    vector<array<double, 2>> filtered;
    vector<array<double, 2>> backward;
    vector<array<double, 2>> emissions;
    vector<double> scales;
    double logLikelihood{0.0};
};

double sampleMean(const vector<double>& values) {
    long double sum = 0.0L;
    for (double value : values) {
        sum += static_cast<long double>(value);
    }
    return static_cast<double>(sum / static_cast<long double>(values.size()));
}

double sampleVariance(const vector<double>& values, double mean) {
    long double sum = 0.0L;
    for (double value : values) {
        const long double deviation =
            static_cast<long double>(value) - mean;
        sum += deviation * deviation;
    }
    return static_cast<double>(
        sum / static_cast<long double>(values.size() - 1));
}

void validateObservations(const vector<double>& observations) {
    if (observations.size() < 2) {
        throw invalid_argument("HMM fitting requires at least two observations");
    }
    for (double observation : observations) {
        if (!isfinite(observation)) {
            throw invalid_argument("HMM observations must be finite");
        }
    }
}

void validateParameters(const TwoStateHmmParameters& parameters) {
    double initialSum = 0.0;
    for (double probability : parameters.initialProbabilities) {
        if (!isfinite(probability) || probability < 0.0 || probability > 1.0) {
            throw invalid_argument("HMM initial probabilities must be valid");
        }
        initialSum += probability;
    }
    if (abs(initialSum - 1.0) > 1e-8) {
        throw invalid_argument("HMM initial probabilities must sum to one");
    }

    for (size_t state = 0; state < kStateCount; ++state) {
        double transitionSum = 0.0;
        for (double probability :
             parameters.transitionProbabilities[state]) {
            if (!isfinite(probability) || probability < 0.0 ||
                probability > 1.0) {
                throw invalid_argument(
                    "HMM transition probabilities must be valid");
            }
            transitionSum += probability;
        }
        if (abs(transitionSum - 1.0) > 1e-8) {
            throw invalid_argument(
                "each HMM transition row must sum to one");
        }
        if (!isfinite(parameters.means[state]) ||
            !isfinite(parameters.variances[state]) ||
            parameters.variances[state] <= 0.0) {
            throw invalid_argument("HMM means and variances must be valid");
        }
    }
}

ForwardBackward runForwardBackward(
    const vector<double>& observations,
    const TwoStateHmmParameters& parameters) {
    const size_t count = observations.size();
    ForwardBackward result;
    result.filtered.resize(count);
    result.backward.resize(count);
    result.emissions.resize(count);
    result.scales.resize(count);
    vector<double> maximumLogEmission(count, 0.0);
    const double logTwoPi = log(2.0 * acos(-1.0));

    for (size_t time = 0; time < count; ++time) {
        array<double, 2> logEmission{};
        for (size_t state = 0; state < kStateCount; ++state) {
            const long double deviation =
                static_cast<long double>(observations[time]) -
                static_cast<long double>(parameters.means[state]);
            const long double standardizedSquared =
                deviation * deviation /
                static_cast<long double>(parameters.variances[state]);
            logEmission[state] =
                -0.5 * (logTwoPi + log(parameters.variances[state]) +
                        static_cast<double>(standardizedSquared));
        }
        maximumLogEmission[time] =
            max(logEmission[0], logEmission[1]);
        if (!isfinite(maximumLogEmission[time])) {
            throw overflow_error("HMM emission likelihood overflow");
        }
        for (size_t state = 0; state < kStateCount; ++state) {
            result.emissions[time][state] =
                exp(logEmission[state] - maximumLogEmission[time]);
        }
    }

    for (size_t state = 0; state < kStateCount; ++state) {
        result.filtered[0][state] =
            parameters.initialProbabilities[state] *
            result.emissions[0][state];
    }
    result.scales[0] =
        result.filtered[0][0] + result.filtered[0][1];
    if (result.scales[0] <= 0.0 || !isfinite(result.scales[0])) {
        throw domain_error("HMM forward probabilities cannot be normalized");
    }
    for (double& probability : result.filtered[0]) {
        probability /= result.scales[0];
    }
    result.logLikelihood =
        log(result.scales[0]) + maximumLogEmission[0];

    for (size_t time = 1; time < count; ++time) {
        for (size_t destination = 0; destination < kStateCount;
             ++destination) {
            double predicted = 0.0;
            for (size_t source = 0; source < kStateCount; ++source) {
                predicted +=
                    result.filtered[time - 1][source] *
                    parameters.transitionProbabilities[source][destination];
            }
            result.filtered[time][destination] =
                predicted * result.emissions[time][destination];
        }
        result.scales[time] =
            result.filtered[time][0] + result.filtered[time][1];
        if (result.scales[time] <= 0.0 ||
            !isfinite(result.scales[time])) {
            throw domain_error("HMM forward probabilities cannot be normalized");
        }
        for (double& probability : result.filtered[time]) {
            probability /= result.scales[time];
        }
        result.logLikelihood +=
            log(result.scales[time]) + maximumLogEmission[time];
    }

    result.backward.back() = {1.0, 1.0};
    for (size_t time = count - 1; time > 0; --time) {
        const size_t previous = time - 1;
        for (size_t source = 0; source < kStateCount; ++source) {
            double probability = 0.0;
            for (size_t destination = 0; destination < kStateCount;
                 ++destination) {
                probability +=
                    parameters.transitionProbabilities[source][destination] *
                    result.emissions[time][destination] *
                    result.backward[time][destination];
            }
            result.backward[previous][source] =
                probability / result.scales[time];
        }
    }
    return result;
}

array<double, 2> posteriorAt(const ForwardBackward& pass, size_t time) {
    array<double, 2> posterior{
        pass.filtered[time][0] * pass.backward[time][0],
        pass.filtered[time][1] * pass.backward[time][1]};
    const double normalizer = posterior[0] + posterior[1];
    if (normalizer <= 0.0 || !isfinite(normalizer)) {
        throw domain_error("HMM posterior probabilities cannot be normalized");
    }
    posterior[0] /= normalizer;
    posterior[1] /= normalizer;
    return posterior;
}

TwoStateHmmParameters maximizeParameters(
    const vector<double>& observations,
    const ForwardBackward& pass,
    const TwoStateHmmParameters& parameters,
    double varianceFloor) {
    const size_t count = observations.size();
    TwoStateHmmParameters updated;
    const array<double, 2> initialPosterior = posteriorAt(pass, 0);
    updated.initialProbabilities = initialPosterior;

    array<array<long double, 2>, 2> transitionCounts{};
    array<long double, 2> stateMass{};
    array<long double, 2> weightedSums{};
    for (size_t time = 0; time + 1 < count; ++time) {
        for (size_t source = 0; source < kStateCount; ++source) {
            for (size_t destination = 0; destination < kStateCount;
                 ++destination) {
                transitionCounts[source][destination] +=
                    static_cast<long double>(pass.filtered[time][source]) *
                    static_cast<long double>(
                        parameters.transitionProbabilities[source][destination]) *
                    static_cast<long double>(
                        pass.emissions[time + 1][destination]) *
                    static_cast<long double>(
                        pass.backward[time + 1][destination]) *
                    static_cast<long double>(
                        1.0 / pass.scales[time + 1]);
            }
        }
    }

    for (size_t time = 0; time < count; ++time) {
        const array<double, 2> posterior = posteriorAt(pass, time);
        for (size_t state = 0; state < kStateCount; ++state) {
            stateMass[state] += static_cast<long double>(posterior[state]);
            weightedSums[state] +=
                static_cast<long double>(posterior[state]) *
                static_cast<long double>(observations[time]);
        }
    }

    for (size_t source = 0; source < kStateCount; ++source) {
        const long double rowTotal =
            transitionCounts[source][0] + transitionCounts[source][1];
        if (rowTotal <= 0.0L) {
            updated.transitionProbabilities[source] = {0.5, 0.5};
        } else {
            for (size_t destination = 0; destination < kStateCount;
                 ++destination) {
                updated.transitionProbabilities[source][destination] =
                    static_cast<double>(
                        (transitionCounts[source][destination] + 1e-10L) /
                        (rowTotal + 2e-10L));
            }
        }
    }

    for (size_t state = 0; state < kStateCount; ++state) {
        if (stateMass[state] <= 1e-12L) {
            updated.means[state] = 0.0;
            updated.variances[state] = varianceFloor;
            continue;
        }
        updated.means[state] = static_cast<double>(
            weightedSums[state] / stateMass[state]);
        long double squaredDeviations = 0.0L;
        for (size_t time = 0; time < count; ++time) {
            const array<double, 2> posterior = posteriorAt(pass, time);
            const long double deviation =
                static_cast<long double>(observations[time]) -
                static_cast<long double>(updated.means[state]);
            squaredDeviations +=
                static_cast<long double>(posterior[state]) * deviation *
                deviation;
        }
        updated.variances[state] = max(
            varianceFloor,
            static_cast<double>(squaredDeviations / stateMass[state]));
    }

    double initialTotal = updated.initialProbabilities[0] +
                          updated.initialProbabilities[1];
    if (initialTotal <= 0.0) {
        updated.initialProbabilities = {0.5, 0.5};
    } else {
        for (double& probability : updated.initialProbabilities) {
            probability /= initialTotal;
        }
    }
    return updated;
}

TwoStateHmmParameters initialize(
    const vector<double>& observations,
    double threshold,
    bool splitByMagnitude,
    double globalMean,
    double varianceFloor) {
    array<long double, 2> sums{};
    array<long double, 2> squaredSums{};
    array<size_t, 2> counts{};
    array<array<double, 2>, 2> transitions{{
        {{1.0, 1.0}}, {{1.0, 1.0}}}};
    vector<size_t> labels(observations.size(), 0);

    for (size_t time = 0; time < observations.size(); ++time) {
        const double value = splitByMagnitude
                                 ? abs(observations[time] - globalMean)
                                 : observations[time];
        labels[time] = value > threshold ? 1u : 0u;
        const size_t state = labels[time];
        sums[state] += static_cast<long double>(observations[time]);
        squaredSums[state] +=
            static_cast<long double>(observations[time]) *
            static_cast<long double>(observations[time]);
        ++counts[state];
        if (time > 0) {
            transitions[labels[time - 1]][state] += 1.0;
        }
    }

    TwoStateHmmParameters parameters;
    parameters.initialProbabilities = {0.5, 0.5};
    for (size_t source = 0; source < kStateCount; ++source) {
        const double rowTotal =
            transitions[source][0] + transitions[source][1];
        for (size_t destination = 0; destination < kStateCount;
             ++destination) {
            parameters.transitionProbabilities[source][destination] =
                transitions[source][destination] / rowTotal;
        }
        if (counts[source] == 0) {
            parameters.means[source] = globalMean;
            parameters.variances[source] = varianceFloor;
            continue;
        }
        parameters.means[source] =
            static_cast<double>(sums[source] /
                                static_cast<long double>(counts[source]));
        const long double mean = parameters.means[source];
        const long double variance =
            squaredSums[source] / static_cast<long double>(counts[source]) -
            mean * mean;
        parameters.variances[source] =
            max(varianceFloor, static_cast<double>(variance));
    }
    return parameters;
}

HmmFit trainStart(const vector<double>& observations,
                  TwoStateHmmParameters parameters,
                  size_t maxIterations,
                  double tolerance,
                  double varianceFloor) {
    double previousLikelihood = -numeric_limits<double>::infinity();
    HmmFit result;
    for (size_t iteration = 0; iteration < maxIterations; ++iteration) {
        const ForwardBackward pass =
            runForwardBackward(observations, parameters);
        const TwoStateHmmParameters updated =
            maximizeParameters(observations, pass, parameters,
                               varianceFloor);
        const ForwardBackward updatedPass =
            runForwardBackward(observations, updated);
        result = {updated, updatedPass.logLikelihood, iteration + 1, false};
        if (isfinite(previousLikelihood) &&
            abs(updatedPass.logLikelihood - previousLikelihood) <=
                tolerance * (1.0 + abs(previousLikelihood))) {
            result.converged = true;
            break;
        }
        previousLikelihood = updatedPass.logLikelihood;
        parameters = updated;
    }
    return result;
}

}  // namespace

HmmFit HiddenMarkovModel::fit(const vector<double>& observations,
                              size_t maxIterations,
                              double tolerance) {
    validateObservations(observations);
    if (maxIterations == 0) {
        throw invalid_argument("maximum HMM iterations must be positive");
    }
    if (!isfinite(tolerance) || tolerance <= 0.0) {
        throw invalid_argument("HMM tolerance must be finite and positive");
    }

    const double globalMean = sampleMean(observations);
    const double globalVariance = sampleVariance(observations, globalMean);
    if (!isfinite(globalVariance) || globalVariance <= 0.0) {
        throw domain_error("HMM fitting requires positive observation variance");
    }
    const double varianceFloor = max(
        globalVariance * 1e-8, numeric_limits<double>::min());

    vector<double> sorted = observations;
    sort(sorted.begin(), sorted.end());
    vector<TwoStateHmmParameters> starts;
    for (double quantile : {0.2, 0.4, 0.6, 0.8}) {
        const size_t index = min(
            sorted.size() - 1,
            static_cast<size_t>(quantile *
                                static_cast<double>(sorted.size() - 1)));
        starts.push_back(initialize(observations, sorted[index], false,
                                    globalMean, varianceFloor));
    }

    vector<double> deviations;
    deviations.reserve(observations.size());
    for (double observation : observations) {
        deviations.push_back(abs(observation - globalMean));
    }
    sort(deviations.begin(), deviations.end());
    const double magnitudeThreshold =
        deviations[deviations.size() / 2];
    starts.push_back(initialize(observations, magnitudeThreshold, true,
                                globalMean, varianceFloor));

    HmmFit best;
    best.logLikelihood = -numeric_limits<double>::infinity();
    for (const TwoStateHmmParameters& start : starts) {
        const HmmFit candidate =
            trainStart(observations, start, maxIterations, tolerance,
                       varianceFloor);
        if (candidate.logLikelihood > best.logLikelihood) {
            best = candidate;
        }
    }
    auto& p = best.parameters;
    if (p.variances[0] > p.variances[1]) {
        swap(p.initialProbabilities[0], p.initialProbabilities[1]);
        swap(p.means[0], p.means[1]);
        swap(p.variances[0], p.variances[1]);
        swap(p.transitionProbabilities[0], p.transitionProbabilities[1]);
        for (auto& row : p.transitionProbabilities) {
            swap(row[0], row[1]);
        }
    }
    return best;
}

vector<array<double, 2>> HiddenMarkovModel::filter(
    const vector<double>& observations,
    const TwoStateHmmParameters& parameters) {
    if (observations.empty()) {
        throw invalid_argument("HMM observations cannot be empty");
    }
    for (double observation : observations) {
        if (!isfinite(observation)) {
            throw invalid_argument("HMM observations must be finite");
        }
    }
    validateParameters(parameters);
    return runForwardBackward(observations, parameters).filtered;
}

}  // namespace qre
