#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <ostream>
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

struct Alert {
    std::string metric;
    double value;
    double limit;
    Date date;
};

struct RiskAlertLimits {
    std::optional<double> maximumDailyVaR;
    std::optional<double> maximumDrawdown;
    double turbulentRegimeProbability{0.8};
};

struct RiskEngineConfig {
    std::string dataFile;
    std::string reportFile;
    std::vector<std::string> symbols;
    std::vector<double> weights;
    double confidence{0.95};
    std::size_t periodsPerYear{252};
    double riskFreeRate{0.0};
    double targetReturn{0.0};
    MissingPolicy missingPolicy{MissingPolicy::DropRow};
    std::optional<Date> startDate;
    std::optional<Date> endDate;
    std::optional<Date> comparisonStartDate;
    std::optional<Date> comparisonEndDate;
    RiskAlertLimits alertLimits;
};

struct RiskSummary {
    Date startDate;
    Date endDate;
    std::size_t observations{0};
    double totalReturn{0.0};
    double meanDailyReturn{0.0};
    double annualizedMeanReturn{0.0};
    double dailyVolatility{0.0};
    double annualizedVolatility{0.0};
    double historicalVaR{0.0};
    double historicalCVaR{0.0};
    double maximumDrawdown{0.0};
    double sharpeRatio{0.0};
    double sortinoRatio{0.0};
    double turbulentRegimeProbability{0.0};
};

struct AssetRiskReport {
    std::string symbol;
    double weight{0.0};
    double annualizedVolatility{0.0};
    double dailyRiskContribution{0.0};
    double annualizedRiskContribution{0.0};
    double percentOfPortfolioVolatility{0.0};
};

struct RiskAlert {
    std::string name;
    std::string message;
    double observedValue{0.0};
    double threshold{0.0};
    std::string unit;
};

struct MetricComparison {
    std::string metric;
    double previousValue{0.0};
    double currentValue{0.0};
    double change{0.0};
    std::string unit;
};

struct RiskComparison {
    RiskSummary previousPeriod;
    std::vector<MetricComparison> metrics;
};

struct RiskReport {
    RiskEngineConfig config;
    RiskSummary summary;
    std::vector<AssetRiskReport> assets;
    std::vector<RiskAlert> alerts;
    std::optional<RiskComparison> historicalComparison;

    // In-memory analytics use a separate metric-oriented CSV schema.
    static void writeCsv(std::ostream& output, const RiskResult& result);
    static std::vector<Alert> evaluateAlerts(
        const RiskResult& result, const std::map<std::string, double>& limits);
};

class RiskEngine {
public:
    // In-memory analysis does not perform file I/O.
    static RiskResult run(const MarketData& data, const Portfolio& portfolio,
                          const RiskConfig& config);

    explicit RiskEngine(RiskEngineConfig config);

    // Calculates the configured periods and writes the report CSV.
    RiskReport run() const;

    // Writes an existing report to a CSV file; failures throw runtime_error.
    static void writeCsv(const RiskReport& report, const std::string& path);

private:
    RiskEngineConfig config_;
};

}  // namespace qre
