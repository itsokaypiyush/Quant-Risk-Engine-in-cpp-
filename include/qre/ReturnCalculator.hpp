#pragma once
#include <vector>

namespace qre {

enum class ReturnType { Simple, Log };

class ReturnCalculator {
public:
    // Returns n-1 values for n prices. O(n) time, O(n) space.
    // Throws std::invalid_argument on fewer than two or non-positive prices.
    static std::vector<double> compute(const std::vector<double>& prices, ReturnType type);
};

}  // namespace qre
