#pragma once

#include <cstddef>
#include <vector>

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
    std::size_t iterations{0};
    bool converged{false};
};

// Conditional variances are forecasts in squared-return units.
// These zero-mean models expect finite, decimal simple returns.
class VolatilityModels {
public:
    // The first value covers the first complete window, then advances by one.
    static std::vector<double> rollingVariance(const std::vector<double>& returns,
                                          std::size_t window);
    static std::vector<double> rollingVolatility(const std::vector<double>& returns,
                                            std::size_t window);

    // The default seed is the full-sample variance; an explicit seed supports
    // reproducible filtering from an externally chosen starting variance.
    static std::vector<double> ewmaVariance(const std::vector<double>& returns,
                                       double lambda = 0.94);
    static std::vector<double> ewmaVariance(const std::vector<double>& returns,
                                       double lambda,
                                       double initialVariance);

    // Forecast returns contain one variance per future period.
    static std::vector<double> ewmaForecast(const std::vector<double>& returns,
                                       std::size_t horizon,
                                       double lambda = 0.94);
    static std::vector<double> ewmaForecast(const std::vector<double>& returns,
                                       std::size_t horizon,
                                       double lambda,
                                       double initialVariance);

    static std::vector<double> archVariance(const std::vector<double>& returns,
                                       const ArchParameters& parameters);
    static std::vector<double> archVariance(const std::vector<double>& returns,
                                       const ArchParameters& parameters,
                                       double initialVariance);
    static std::vector<double> archForecast(const std::vector<double>& returns,
                                       std::size_t horizon,
                                       const ArchParameters& parameters);
    static std::vector<double> archForecast(const std::vector<double>& returns,
                                       std::size_t horizon,
                                       const ArchParameters& parameters,
                                       double initialVariance);

    static double garchLongRunVariance(const GarchParameters& parameters);
    static std::vector<double> garchVariance(const std::vector<double>& returns,
                                        const GarchParameters& parameters);
    static std::vector<double> garchVariance(const std::vector<double>& returns,
                                        const GarchParameters& parameters,
                                        double initialVariance);
    static std::vector<double> garchForecast(const std::vector<double>& returns,
                                        std::size_t horizon,
                                        const GarchParameters& parameters);
    static std::vector<double> garchForecast(const std::vector<double>& returns,
                                        std::size_t horizon,
                                        const GarchParameters& parameters,
                                        double initialVariance);

    // Gaussian quasi-maximum likelihood with a constrained Nelder-Mead search.
    // Returns the best finite fit; converged indicates the stopping criterion.
    static GarchFit fitGarch(const std::vector<double>& returns,
                             std::size_t maxIterations = 3000,
                             double tolerance = 1e-8);
};

} // namespace qre
