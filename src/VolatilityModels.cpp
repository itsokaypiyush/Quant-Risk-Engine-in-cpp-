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

} // namespace qre
