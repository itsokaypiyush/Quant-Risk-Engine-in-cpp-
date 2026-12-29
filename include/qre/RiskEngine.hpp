#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "qre/Date.hpp"
#include "qre/MarketData.hpp"
#include "qre/Portfolio.hpp"
#include "qre/StochasticVolatility.hpp"

namespace qre {

struct HestonConfig {
    HestonParameters parameters;
    double timeStep;
};

struct RiskConfig {
    double confidence{0.95};
    double lambda{0.94};
    std::size_t paths{10000};
    std::size_t horizon{1};
    std::uint64_t seed{42};
    std::size_t periodsPerYear{252};
    double riskFreeRate{0};
    std::optional<double> evtThreshold;
    std::optional<HestonConfig> heston;
    bool compound{false};
};

struct Metric {
    std::string name;
    std::string scope;
    std::optional<double> value;
    std::string note;
};

struct RiskResult {
    Date asOfDate;
    std::vector<double> portfolioReturns;
    std::vector<Metric> metrics;

    const Metric& at(const std::string& name,
                     const std::string& scope = "PORTFOLIO") const;
};

class RiskEngine {
public:
    static RiskResult run(const MarketData& data, const Portfolio& portfolio,
                          const RiskConfig& config);
};

}  // namespace qre
