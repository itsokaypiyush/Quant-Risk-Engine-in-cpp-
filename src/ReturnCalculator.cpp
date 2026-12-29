#include "qre/ReturnCalculator.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

using namespace std;

namespace qre {

vector<double> ReturnCalculator::compute(const vector<double>& prices, ReturnType type) {
    if (prices.size() < 2) throw invalid_argument("need at least two prices");
    for (double p : prices) {
        if (!isfinite(p) || p <= 0.0) {
            throw invalid_argument("prices must be finite and positive");
        }
    }
    vector<double> out;
    out.reserve(prices.size() - 1);
    for (size_t t = 1; t < prices.size(); ++t) {
        out.push_back(type == ReturnType::Simple
                          ? prices[t] / prices[t - 1] - 1.0
                          : log(prices[t]) - log(prices[t - 1]));
    }
    return out;
}

}  // namespace qre
