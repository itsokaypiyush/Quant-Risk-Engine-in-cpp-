#pragma once

#include <cstddef>
#include <string>
#include <vector>

using namespace std;

namespace qre {

// A portfolio is a set of named assets and their relative weights.
// Long-only portfolios and short positions are both supported.
class Portfolio {
public:
    Portfolio(const vector<string>& symbols, const vector<double>& weights);

    const vector<string>& symbols() const noexcept { return symbols_; }
    const vector<double>& weights() const noexcept { return weights_; }
    size_t size() const noexcept { return weights_.size(); }

    double grossExposure() const noexcept;
    double netExposure() const noexcept;

    // The mean-return vector must have one value per portfolio symbol.
    double expectedReturn(const vector<double>& meanReturns) const;

    // The covariance matrix must be square and match the portfolio size.
    double variance(const vector<vector<double>>& covariance) const;
    double volatility(const vector<vector<double>>& covariance) const;

    vector<double> marginalRiskContributions(
        const vector<vector<double>>& covariance) const;
    vector<double> riskContributions(
        const vector<vector<double>>& covariance) const;

    // diversificationRatio = sum(abs(w_i) * sigma_i) / portfolio volatility.
    // The covariance matrix supplies diagonal variances used to calculate sigma_i.
    double diversificationRatio(const vector<vector<double>>& covariance) const;

private:
    vector<string> symbols_;
    vector<double> weights_;

    static void validateMeanReturns(const vector<double>& meanReturns,
                                    size_t portfolioSize);
    static void validateCovariance(const vector<vector<double>>& covariance,
                                   size_t portfolioSize);
};

} // namespace qre
