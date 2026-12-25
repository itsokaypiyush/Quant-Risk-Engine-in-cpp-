#pragma once

#include <bits/stdc++.h>

using namespace std;

namespace qre {

struct GarchParameters {
    double omega{0.0};
    double alpha{0.0};
    double beta{0.0};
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
};

} // namespace qre
