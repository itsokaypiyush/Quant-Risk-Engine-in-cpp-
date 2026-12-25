#pragma once

#include <bits/stdc++.h>

using namespace std;

namespace qre {

class Statistics {
public:
    // Variance and volatility use the sample denominator (n - 1).
    static double mean(const vector<double>& values);
    static double variance(const vector<double>& values);
    static double volatility(const vector<double>& values);
    static double annualizedVolatility(const vector<double>& values);
};

}  // namespace qre
