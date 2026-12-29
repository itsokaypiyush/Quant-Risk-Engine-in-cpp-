#pragma once

#include <cstddef>
#include <vector>

using namespace std;

namespace qre {

struct GarchParameters {
    double omega{0.0};
    double alpha{0.0};
    double beta{0.0};
};

struct ArchParameters {
    double omega{0.0};
    double alpha{0.0};
};

struct GarchFit {
    GarchParameters parameters;
    double logLikelihood{0.0};
    size_t iterations{0};
    bool converged{false};
};

// Conditional variances are forecasts in squared-return units.
// These zero-mean models expect finite, decimal simple returns.
class VolatilityModels {
public:
    // The first value covers the first complete window, then advances by one.
    static vector<double> rollingVariance(const vector<double>& returns,
                                          size_t window);
    static vector<double> rollingVolatility(const vector<double>& returns,
                                            size_t window);

    // The default seed is the full-sample variance; an explicit seed supports
    // reproducible filtering from an externally chosen starting variance.
    static vector<double> ewmaVariance(const vector<double>& returns,
                                       double lambda = 0.94);
    static vector<double> ewmaVariance(const vector<double>& returns,
                                       double lambda,
                                       double initialVariance);

    // Forecast returns contain one variance per future period.
    static vector<double> ewmaForecast(const vector<double>& returns,
                                       size_t horizon,
                                       double lambda = 0.94);
    static vector<double> ewmaForecast(const vector<double>& returns,
                                       size_t horizon,
                                       double lambda,
                                       double initialVariance);

    static vector<double> archVariance(const vector<double>& returns,
                                       const ArchParameters& parameters);
    static vector<double> archVariance(const vector<double>& returns,
                                       const ArchParameters& parameters,
                                       double initialVariance);
    static vector<double> archForecast(const vector<double>& returns,
                                       size_t horizon,
                                       const ArchParameters& parameters);
    static vector<double> archForecast(const vector<double>& returns,
                                       size_t horizon,
                                       const ArchParameters& parameters,
                                       double initialVariance);

    static double garchLongRunVariance(const GarchParameters& parameters);
    static vector<double> garchVariance(const vector<double>& returns,
                                        const GarchParameters& parameters);
    static vector<double> garchVariance(const vector<double>& returns,
                                        const GarchParameters& parameters,
                                        double initialVariance);
    static vector<double> garchForecast(const vector<double>& returns,
                                        size_t horizon,
                                        const GarchParameters& parameters);
    static vector<double> garchForecast(const vector<double>& returns,
                                        size_t horizon,
                                        const GarchParameters& parameters,
                                        double initialVariance);

    // Gaussian quasi-maximum likelihood with a constrained Nelder-Mead search.
    // Returns the best finite fit; converged indicates the stopping criterion.
    static GarchFit fitGarch(const vector<double>& returns,
                             size_t maxIterations = 3000,
                             double tolerance = 1e-8);
};

} // namespace qre
