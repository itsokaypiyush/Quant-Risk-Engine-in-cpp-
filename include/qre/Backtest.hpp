#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "qre/VolatilityModels.hpp"

namespace qre {

enum class VaRModel { Historical, Parametric, Ewma, Arch, Garch, Hmm };

struct BacktestConfig {
    std::size_t window{250};
    double confidence{0.99};
    VaRModel model{VaRModel::Historical};
    double lambda{0.94};
    std::optional<ArchParameters> arch;
};

struct Forecast {
    std::size_t index;
    double valueAtRisk;
    double actualReturn;
    bool exceeded;
};

struct KupiecResult {
    double likelihoodRatio;
    bool rejectAtFivePercent;
};

struct BacktestResult {
    std::vector<Forecast> forecasts;
    std::size_t exceedances;
    KupiecResult coverage;
};

class Backtest {
public:
    static KupiecResult kupiec(std::size_t forecasts, std::size_t exceedances,
                               double tailProbability);
    // Each index refers to a return. The estimation window excludes that index.
    static BacktestResult run(const std::vector<double>& returns,
                              const BacktestConfig& config);
};

}  // namespace qre
