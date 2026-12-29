#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace qre {

// A portfolio is a set of named assets and their relative weights.
// Long-only portfolios and short positions are both supported.
class Portfolio {
public:
    Portfolio(const std::vector<std::string>& symbols, const std::vector<double>& weights);

    const std::vector<std::string>& symbols() const noexcept { return symbols_; }
    const std::vector<double>& weights() const noexcept { return weights_; }
    std::size_t size() const noexcept { return weights_.size(); }

    double grossExposure() const noexcept;
    double netExposure() const noexcept;

    // The mean-return vector must have one value per portfolio symbol.
    double expectedReturn(const std::vector<double>& meanReturns) const;

    // The covariance matrix must be square and match the portfolio size.
    double variance(const std::vector<std::vector<double>>& covariance) const;
    double volatility(const std::vector<std::vector<double>>& covariance) const;

    std::vector<double> marginalRiskContributions(
        const std::vector<std::vector<double>>& covariance) const;
    std::vector<double> riskContributions(
        const std::vector<std::vector<double>>& covariance) const;

    // diversificationRatio = sum(abs(w_i) * sigma_i) / portfolio volatility.
    // The covariance matrix supplies diagonal variances used to calculate sigma_i.
    double diversificationRatio(const std::vector<std::vector<double>>& covariance) const;

private:
    std::vector<std::string> symbols_;
    std::vector<double> weights_;

    static void validateMeanReturns(const std::vector<double>& meanReturns,
                                    std::size_t portfolioSize);
    static void validateCovariance(const std::vector<std::vector<double>>& covariance,
                                   std::size_t portfolioSize);
};

} // namespace qre
