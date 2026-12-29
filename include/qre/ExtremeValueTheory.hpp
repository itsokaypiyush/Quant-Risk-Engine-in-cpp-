#pragma once

#include <cstddef>
#include <vector>

using namespace std;

namespace qre {

struct GeneralizedParetoFit {
    double threshold{0.0};
    double shape{0.0};
    double scale{0.0};
    double exceedanceProbability{0.0};
    size_t tailObservations{0};
    size_t totalObservations{0};
};

class ExtremeValueTheory {
public:
    // Fits a GPD to losses strictly above the configurable threshold.
    // At least minTailObservations exceedances are required (default: 20).
    static GeneralizedParetoFit fit(
        const vector<double>& losses,
        double threshold,
        size_t minTailObservations = 20);

    // confidence is a decimal probability, for example 0.995.
    // The requested quantile must lie beyond the fitted threshold.
    static double valueAtRisk(const GeneralizedParetoFit& fit,
                              double confidence);
    static double conditionalValueAtRisk(const GeneralizedParetoFit& fit,
                                         double confidence);
};

}  // namespace qre
