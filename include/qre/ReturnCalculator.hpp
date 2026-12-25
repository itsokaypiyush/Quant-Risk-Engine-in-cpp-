#pragma once

#include <bits/stdc++.h>

using namespace std;

namespace qre {

enum class ReturnType { Simple, Log };

class ReturnCalculator {
public:
    // Returns n-1 values for n prices. O(n) time, O(n) space.
    // Throws invalid_argument on fewer than two or non-positive prices.
    static vector<double> compute(const vector<double>& prices, ReturnType type);
};

}  // namespace qre
