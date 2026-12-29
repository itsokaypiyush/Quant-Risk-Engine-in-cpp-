#pragma once

#include <cstddef>
#include <vector>

namespace qre {

struct GeneralizedParetoFit {
    double threshold{0.0};
    double shape{0.0};
    double scale{0.0};
    double exceedanceProbability{0.0};
    std::size_t tailObservations{0};
    std::size_t totalObservations{0};
    // False at the iteration limit or within 1e-7 of either shape bound.
    bool converged{false};
    std::size_t iterations{0};
};

class ExtremeValueTheory {
public:
    // Fits a GPD to losses strictly above the configurable threshold.
    // At least minTailObservations exceedances are required (default: 20).
    static GeneralizedParetoFit fit(
        const std::vector<double>& losses,
        double threshold,
        std::size_t minTailObservations = 20);

    // confidence is a decimal probability or percentage, e.g. 0.995 or 99.5.
    // The requested quantile must lie beyond the fitted threshold.
    static double valueAtRisk(const GeneralizedParetoFit& fit,
                              double confidence);
    static double conditionalValueAtRisk(const GeneralizedParetoFit& fit,
                                         double confidence);
};

}  // namespace qre
