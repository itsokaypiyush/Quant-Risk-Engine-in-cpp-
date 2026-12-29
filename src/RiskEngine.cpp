#include "qre/RiskEngine.hpp"

#include <bits/stdc++.h>

#include "qre/CovarianceCalculator.hpp"
#include "qre/HiddenMarkovModel.hpp"
#include "qre/Portfolio.hpp"
#include "qre/ReturnCalculator.hpp"
#include "qre/RiskMetrics.hpp"
#include "qre/Statistics.hpp"

namespace qre {
namespace {

bool withinRange(const Date& date,
                 const std::optional<Date>& start,
                 const std::optional<Date>& end) {
    const bool afterStart = !start || !(date < *start);
    const bool beforeEnd = !end || !(*end < date);
    return afterStart && beforeEnd;
}

void validateRange(const std::optional<Date>& start,
                   const std::optional<Date>& end,
                   const std::string& name) {
    if (start && end && *end < *start) {
        throw std::invalid_argument(name + " end date precedes start date");
    }
}

void validateConfig(const RiskEngineConfig& config) {
    if (config.dataFile.empty()) {
        throw std::invalid_argument("data file path must not be empty");
    }
    if (config.reportFile.empty()) {
        throw std::invalid_argument("report file path must not be empty");
    }
    Portfolio portfolio(config.symbols, config.weights);
    (void)portfolio;
    double normalizedConfidence = config.confidence;
    if (normalizedConfidence > 1.0) {
        if (normalizedConfidence < 1.5) {
            throw std::invalid_argument(
                "confidence must be a decimal or percentage between 0 and 100");
        }
        normalizedConfidence /= 100.0;
    }
    if (!std::isfinite(normalizedConfidence) ||
        normalizedConfidence <= 0.0 || normalizedConfidence >= 1.0) {
        throw std::invalid_argument(
            "confidence must be a decimal or percentage between 0 and 100");
    }
    if (config.periodsPerYear == 0) {
        throw std::invalid_argument("periods per year must be positive");
    }
    if (!std::isfinite(config.riskFreeRate) ||
        !std::isfinite(config.targetReturn)) {
        throw std::invalid_argument("return targets must be finite");
    }
    const auto validateLimit = [](const std::optional<double>& limit,
                                  const std::string& name) {
        if (limit && (!std::isfinite(*limit) || *limit < 0.0)) {
            throw std::invalid_argument(name + " must be finite and non-negative");
        }
    };
    validateLimit(config.alertLimits.maximumDailyVaR, "daily VaR limit");
    validateLimit(config.alertLimits.maximumDrawdown, "drawdown limit");
    if (!std::isfinite(config.alertLimits.turbulentRegimeProbability) ||
        config.alertLimits.turbulentRegimeProbability < 0.0 ||
        config.alertLimits.turbulentRegimeProbability > 1.0) {
        throw std::invalid_argument(
            "turbulent regime probability threshold must be in [0, 1]");
    }
    validateRange(config.startDate, config.endDate, "report");
    const bool hasComparisonStart = config.comparisonStartDate.has_value();
    const bool hasComparisonEnd = config.comparisonEndDate.has_value();
    if (hasComparisonStart != hasComparisonEnd) {
        throw std::invalid_argument(
            "historical comparison requires both start and end dates");
    }
    validateRange(config.comparisonStartDate, config.comparisonEndDate,
                  "comparison");
}

RiskSummary calculateSummary(const MarketData& data,
                             const Portfolio& portfolio,
                             const RiskEngineConfig& config,
                             const std::optional<Date>& start,
                             const std::optional<Date>& end,
                             std::vector<AssetRiskReport>* assetReports) {
    std::vector<std::vector<double>> assetReturns;
    assetReturns.reserve(portfolio.size());
    for (const std::string& symbol : portfolio.symbols()) {
        assetReturns.push_back(
            ReturnCalculator::compute(data.prices(symbol), ReturnType::Simple));
    }

    std::vector<Date> observationDates;
    std::vector<std::vector<double>> selectedAssetReturns(
        portfolio.size());
    for (std::size_t observation = 0;
         observation < data.size() - 1;
         ++observation) {
        const Date& date = data.dates()[observation + 1];
        if (!withinRange(date, start, end)) {
            continue;
        }
        observationDates.push_back(date);
        for (std::size_t asset = 0; asset < portfolio.size(); ++asset) {
            selectedAssetReturns[asset].push_back(
                assetReturns[asset][observation]);
        }
    }
    if (observationDates.size() < 2) {
        throw std::invalid_argument(
            "selected date range must contain at least two daily returns");
    }

    std::vector<double> portfolioReturns(observationDates.size(), 0.0);
    for (std::size_t asset = 0; asset < portfolio.size(); ++asset) {
        for (std::size_t observation = 0;
             observation < portfolioReturns.size();
             ++observation) {
            portfolioReturns[observation] +=
                portfolio.weights()[asset] *
                selectedAssetReturns[asset][observation];
        }
    }
    for (double value : portfolioReturns) {
        if (!std::isfinite(value)) {
            throw std::overflow_error("portfolio return is outside double range");
        }
    }

    const std::vector<std::vector<double>> covariance =
        CovarianceCalculator::covarianceMatrix(selectedAssetReturns);
    const double dailyVolatility =
        portfolio.volatility(covariance);
    const std::vector<double> dailyContributions =
        portfolio.riskContributions(covariance);

    std::vector<double> wealth;
    wealth.reserve(portfolioReturns.size() + 1);
    wealth.push_back(1.0);
    for (double value : portfolioReturns) {
        const double nextValue = wealth.back() * (1.0 + value);
        if (!std::isfinite(nextValue) || nextValue <= 0.0) {
            throw std::domain_error(
                "portfolio wealth must remain finite and positive to calculate drawdown");
        }
        wealth.push_back(nextValue);
    }

    const HmmFit regimeFit = HiddenMarkovModel::fit(portfolioReturns);
    const std::vector<std::array<double, 2>> regimeProbabilities =
        HiddenMarkovModel::filter(portfolioReturns, regimeFit.parameters);
    const std::size_t turbulentState =
        regimeFit.parameters.variances[0] >= regimeFit.parameters.variances[1]
            ? 0u
            : 1u;

    RiskSummary summary;
    summary.startDate = observationDates.front();
    summary.endDate = observationDates.back();
    summary.observations = portfolioReturns.size();
    summary.totalReturn = wealth.back() - 1.0;
    summary.meanDailyReturn = Statistics::mean(portfolioReturns);
    summary.annualizedMeanReturn =
        summary.meanDailyReturn * static_cast<double>(config.periodsPerYear);
    summary.dailyVolatility = dailyVolatility;
    summary.annualizedVolatility =
        dailyVolatility * std::sqrt(static_cast<double>(config.periodsPerYear));
    summary.historicalVaR =
        RiskMetrics::historicalVaR(portfolioReturns, config.confidence);
    summary.historicalCVaR =
        RiskMetrics::historicalCVaR(portfolioReturns, config.confidence);
    summary.maximumDrawdown = RiskMetrics::maximumDrawdown(wealth);
    summary.sharpeRatio =
        RiskMetrics::sharpeRatio(portfolioReturns, config.riskFreeRate,
                                 config.periodsPerYear);
    summary.sortinoRatio =
        RiskMetrics::sortinoRatio(portfolioReturns, config.targetReturn,
                                  config.periodsPerYear);
    summary.turbulentRegimeProbability =
        regimeProbabilities.back()[turbulentState];

    if (assetReports != nullptr) {
        assetReports->clear();
        assetReports->reserve(portfolio.size());
        for (std::size_t asset = 0; asset < portfolio.size(); ++asset) {
            assetReports->push_back({
                portfolio.symbols()[asset],
                portfolio.weights()[asset],
                std::sqrt(covariance[asset][asset] *
                          static_cast<double>(config.periodsPerYear)),
                dailyContributions[asset],
                dailyContributions[asset] *
                    std::sqrt(static_cast<double>(config.periodsPerYear)),
                dailyVolatility == 0.0
                    ? 0.0
                    : dailyContributions[asset] / dailyVolatility * 100.0});
        }
    }
    return summary;
}

std::vector<MetricComparison> compare(const RiskSummary& previous,
                                      const RiskSummary& current) {
    const auto add = [](std::vector<MetricComparison>& metrics,
                        const std::string& name,
                        double previousValue,
                        double currentValue,
                        const std::string& unit) {
        metrics.push_back(
            {name, previousValue, currentValue,
             currentValue - previousValue, unit});
    };
    std::vector<MetricComparison> metrics;
    add(metrics, "total_return", previous.totalReturn, current.totalReturn,
        "period decimal return");
    add(metrics, "mean_daily_return", previous.meanDailyReturn,
        current.meanDailyReturn, "daily decimal return");
    add(metrics, "annualized_mean_return", previous.annualizedMeanReturn,
        current.annualizedMeanReturn, "annualized arithmetic decimal return");
    add(metrics, "daily_volatility", previous.dailyVolatility,
        current.dailyVolatility, "daily decimal volatility");
    add(metrics, "annualized_volatility", previous.annualizedVolatility,
        current.annualizedVolatility, "annualized decimal volatility");
    add(metrics, "historical_var", previous.historicalVaR,
        current.historicalVaR, "daily positive loss");
    add(metrics, "historical_cvar", previous.historicalCVaR,
        current.historicalCVaR, "daily positive loss");
    add(metrics, "maximum_drawdown", previous.maximumDrawdown,
        current.maximumDrawdown, "period decimal loss");
    add(metrics, "sharpe_ratio", previous.sharpeRatio,
        current.sharpeRatio, "annualized ratio");
    add(metrics, "sortino_ratio", previous.sortinoRatio,
        current.sortinoRatio, "annualized ratio");
    add(metrics, "turbulent_regime_probability",
        previous.turbulentRegimeProbability,
        current.turbulentRegimeProbability, "probability");
    return metrics;
}

std::string csv(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) {
        return value;
    }
    std::string escaped = "\"";
    for (char character : value) {
        if (character == '"') {
            escaped += "\"\"";
        } else {
            escaped += character;
        }
    }
    escaped += '"';
    return escaped;
}

std::string number(double value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(std::numeric_limits<double>::max_digits10)
           << value;
    return stream.str();
}

void writeRow(std::ostream& output,
              const std::string& section,
              const std::string& metric,
              const std::string& value,
              const std::string& unit,
              const std::string& period = "",
              const std::string& details = "") {
    output << csv(section) << ',' << csv(metric) << ',' << csv(value) << ','
           << csv(unit) << ',' << csv(period) << ',' << csv(details) << '\n';
}

void writeSummary(std::ostream& output,
                  const RiskSummary& summary,
                  const std::string& period) {
    writeRow(output, "summary", "start_date", summary.startDate.toString(),
             "date", period);
    writeRow(output, "summary", "end_date", summary.endDate.toString(),
             "date", period);
    writeRow(output, "summary", "observations",
             std::to_string(summary.observations), "daily returns", period);
    writeRow(output, "summary", "total_return", number(summary.totalReturn),
             "period decimal return", period);
    writeRow(output, "summary", "mean_daily_return",
             number(summary.meanDailyReturn), "daily decimal return", period);
    writeRow(output, "summary", "annualized_mean_return",
             number(summary.annualizedMeanReturn),
             "annualized arithmetic decimal return", period);
    writeRow(output, "summary", "daily_volatility",
             number(summary.dailyVolatility), "daily decimal volatility",
             period);
    writeRow(output, "summary", "annualized_volatility",
             number(summary.annualizedVolatility),
             "annualized decimal volatility", period);
    writeRow(output, "summary", "historical_var",
             number(summary.historicalVaR), "daily positive loss", period);
    writeRow(output, "summary", "historical_cvar",
             number(summary.historicalCVaR), "daily positive loss", period);
    writeRow(output, "summary", "maximum_drawdown",
             number(summary.maximumDrawdown), "period decimal loss", period);
    writeRow(output, "summary", "sharpe_ratio", number(summary.sharpeRatio),
             "annualized ratio", period);
    writeRow(output, "summary", "sortino_ratio", number(summary.sortinoRatio),
             "annualized ratio", period);
    writeRow(output, "summary", "turbulent_regime_probability",
             number(summary.turbulentRegimeProbability), "probability",
             period);
}

}  // namespace

RiskEngine::RiskEngine(RiskEngineConfig config) : config_(std::move(config)) {
    validateConfig(config_);
}

RiskReport RiskEngine::run() const {
    const MarketData data =
        MarketData::fromFile(config_.dataFile, config_.missingPolicy);
    const Portfolio portfolio(config_.symbols, config_.weights);

    RiskReport report;
    report.config = config_;
    report.summary = calculateSummary(data, portfolio, config_,
                                      config_.startDate, config_.endDate,
                                      &report.assets);

    if (config_.alertLimits.maximumDailyVaR &&
        report.summary.historicalVaR >
            *config_.alertLimits.maximumDailyVaR) {
        report.alerts.push_back({
            "daily_var",
            "Daily historical VaR exceeds its configured limit.",
            report.summary.historicalVaR,
            *config_.alertLimits.maximumDailyVaR,
            "daily positive loss"});
    }
    if (config_.alertLimits.maximumDrawdown &&
        report.summary.maximumDrawdown >
            *config_.alertLimits.maximumDrawdown) {
        report.alerts.push_back({
            "maximum_drawdown",
            "Maximum drawdown exceeds its configured limit.",
            report.summary.maximumDrawdown,
            *config_.alertLimits.maximumDrawdown,
            "period decimal loss"});
    }
    if (report.summary.turbulentRegimeProbability >=
        config_.alertLimits.turbulentRegimeProbability) {
        report.alerts.push_back({
            "turbulent_regime",
            "The filtered probability of the higher-volatility regime meets or exceeds its limit.",
            report.summary.turbulentRegimeProbability,
            config_.alertLimits.turbulentRegimeProbability,
            "probability"});
    }

    if (config_.comparisonStartDate) {
        if (!(*config_.comparisonEndDate < report.summary.startDate)) {
            throw std::invalid_argument(
                "historical comparison must end before the current report period");
        }
        const RiskSummary previous = calculateSummary(
            data, portfolio, config_, config_.comparisonStartDate,
            config_.comparisonEndDate, nullptr);
        report.historicalComparison =
            RiskComparison{previous, compare(previous, report.summary)};
    }

    writeCsv(report, config_.reportFile);
    return report;
}

void RiskEngine::writeCsv(const RiskReport& report, const std::string& path) {
    if (path.empty()) {
        throw std::invalid_argument("report file path must not be empty");
    }
    std::ofstream output(path, std::ios::out | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("cannot open report file for writing: " + path);
    }
    output.imbue(std::locale::classic());
    output << "section,metric,value,unit,period,details\n";
    writeRow(output, "settings", "data_file", report.config.dataFile, "");
    writeRow(output, "settings", "report_file", path, "");
    writeRow(output, "settings", "confidence", number(report.config.confidence),
             "probability or percent");
    writeRow(output, "settings", "periods_per_year",
             std::to_string(report.config.periodsPerYear), "periods");
    writeRow(output, "settings", "risk_free_rate",
             number(report.config.riskFreeRate), "daily decimal return");
    writeRow(output, "settings", "target_return",
             number(report.config.targetReturn), "daily decimal return");
    writeRow(output, "settings", "missing_policy",
             report.config.missingPolicy == MissingPolicy::DropRow
                 ? "DropRow"
                 : "ForwardFill",
             "");
    if (report.config.startDate) {
        writeRow(output, "settings", "requested_start_date",
                 report.config.startDate->toString(), "date");
    }
    if (report.config.endDate) {
        writeRow(output, "settings", "requested_end_date",
                 report.config.endDate->toString(), "date");
    }
    if (report.config.comparisonStartDate) {
        writeRow(output, "settings", "comparison_start_date",
                 report.config.comparisonStartDate->toString(), "date");
        writeRow(output, "settings", "comparison_end_date",
                 report.config.comparisonEndDate->toString(), "date");
    }
    if (report.config.alertLimits.maximumDailyVaR) {
        writeRow(output, "settings", "maximum_daily_var",
                 number(*report.config.alertLimits.maximumDailyVaR),
                 "daily positive loss");
    }
    if (report.config.alertLimits.maximumDrawdown) {
        writeRow(output, "settings", "maximum_drawdown",
                 number(*report.config.alertLimits.maximumDrawdown),
                 "period decimal loss");
    }
    writeRow(output, "settings", "turbulent_regime_probability_limit",
             number(report.config.alertLimits.turbulentRegimeProbability),
             "probability");

    writeSummary(output, report.summary, "current");
    for (const AssetRiskReport& asset : report.assets) {
        writeRow(output, "asset", "weight", number(asset.weight),
                 "portfolio weight", "current", asset.symbol);
        writeRow(output, "asset", "annualized_volatility",
                 number(asset.annualizedVolatility),
                 "annualized decimal volatility", "current", asset.symbol);
        writeRow(output, "asset", "daily_risk_contribution",
                 number(asset.dailyRiskContribution),
                 "daily decimal volatility", "current", asset.symbol);
        writeRow(output, "asset", "annualized_risk_contribution",
                 number(asset.annualizedRiskContribution),
                 "annualized decimal volatility", "current", asset.symbol);
        writeRow(output, "asset", "percent_of_portfolio_volatility",
                 number(asset.percentOfPortfolioVolatility), "percent",
                 "current", asset.symbol);
    }
    for (const RiskAlert& alert : report.alerts) {
        writeRow(output, "alert", alert.name, number(alert.observedValue),
                 alert.unit, "current",
                 alert.message + " threshold=" + number(alert.threshold));
    }
    if (report.historicalComparison) {
        const RiskComparison& comparison = *report.historicalComparison;
        writeSummary(output, comparison.previousPeriod, "previous");
        for (const MetricComparison& metric : comparison.metrics) {
            writeRow(output, "comparison", metric.metric, number(metric.change),
                     metric.unit, "current_minus_previous",
                     "previous=" + number(metric.previousValue) +
                         ";current=" + number(metric.currentValue));
        }
    }
    output.flush();
    if (!output) {
        throw std::runtime_error("failed while writing report file: " + path);
    }
    output.close();
    if (!output) {
        throw std::runtime_error("failed while closing report file: " + path);
    }
}

}  // namespace qre
