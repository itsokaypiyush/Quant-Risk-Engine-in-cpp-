#include "qre/ReturnCalculator.hpp"

#include <cmath>
#include <stdexcept>

namespace qre {

std::vector<double> ReturnCalculator::compute(const std::vector<double>& prices, ReturnType type) {
    if (prices.size() < 2) throw std::invalid_argument("need at least two prices");
    for (double p : prices) {
        if (!std::isfinite(p) || p <= 0.0) {
            throw std::invalid_argument("prices must be finite and positive");
        }
    }
    std::vector<double> out;
    out.reserve(prices.size() - 1);
    for (std::size_t t = 1; t < prices.size(); ++t) {
        out.push_back(type == ReturnType::Simple
                          ? prices[t] / prices[t - 1] - 1.0
                          : std::log(prices[t]) - std::log(prices[t - 1]));
    }
    return out;
}

}  // namespace qre
