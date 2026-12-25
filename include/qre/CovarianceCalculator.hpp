#pragma once

#include <bits/stdc++.h>

using namespace std;

namespace qre {

class CovarianceCalculator {
public:
    // Correlation throws domain_error when either series has zero variance.
    static double covariance(const vector<double>& x, const vector<double>& y);
    static double correlation(const vector<double>& x, const vector<double>& y);

    // Each input vector is one asset's time series.
    static vector<vector<double>> covarianceMatrix(
        const vector<vector<double>>& series);
    static vector<vector<double>> correlationMatrix(
        const vector<vector<double>>& series);

    static double beta(const vector<double>& asset, const vector<double>& market);
};

}  // namespace qre
