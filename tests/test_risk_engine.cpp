#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>

#include "qre/RiskEngine.hpp"
#include "qre/RiskReport.hpp"

using namespace qre;
using namespace std;

namespace {

string temporaryReportPath() {
    const auto stamp = chrono::steady_clock::now().time_since_epoch().count();
    return string(QRE_TEST_DIR) + "/qre-risk-report-" + to_string(stamp) + ".csv";
}

}  // namespace

TEST(RiskEngine, RunsSampleDataWritesReportAndComparesPeriods) {
    const string reportPath = temporaryReportPath();
    RiskEngineConfig config;
    config.dataFile = QRE_SAMPLE_DATA;
    config.reportFile = reportPath;
    config.symbols = {"TECH", "BANK"};
    config.weights = {0.6, 0.4};
    config.startDate = Date::parse("2025-06-02");
    config.endDate = Date::parse("2025-11-24");
    config.comparisonStartDate = Date::parse("2024-12-02");
    config.comparisonEndDate = Date::parse("2025-05-30");
    config.alertLimits.maximumDailyVaR = 0.0;
    config.alertLimits.maximumDrawdown = 0.0;

    RiskEngineConfig overlappingComparison = config;
    overlappingComparison.comparisonStartDate = Date::parse("2025-07-01");
    overlappingComparison.comparisonEndDate = Date::parse("2025-08-01");
    EXPECT_THROW((void)RiskEngine(overlappingComparison).run(),
                 invalid_argument);

    const RiskReport report = RiskEngine(config).run();
    ASSERT_EQ(report.assets.size(), 2u);
    ASSERT_TRUE(report.historicalComparison.has_value());
    EXPECT_EQ(report.summary.startDate.toString(), "2025-06-02");
    EXPECT_EQ(report.summary.endDate.toString(), "2025-11-24");
    EXPECT_GT(report.summary.observations, 2u);
    EXPECT_GT(report.summary.annualizedVolatility, 0.0);
    EXPECT_GE(report.summary.historicalVaR, 0.0);
    EXPECT_GE(report.summary.historicalCVaR, 0.0);
    EXPECT_GE(report.summary.maximumDrawdown, 0.0);
    EXPECT_GE(report.summary.turbulentRegimeProbability, 0.0);
    EXPECT_LE(report.summary.turbulentRegimeProbability, 1.0);
    EXPECT_NEAR(report.assets[0].percentOfPortfolioVolatility +
                    report.assets[1].percentOfPortfolioVolatility,
                100.0, 1e-8);
    EXPECT_EQ(report.historicalComparison->metrics.size(), 11u);
    EXPECT_FALSE(report.alerts.empty());
    EXPECT_TRUE(any_of(report.alerts.begin(), report.alerts.end(),
                       [](const RiskAlert& alert) {
                           return alert.name == "maximum_drawdown";
                       }));

    ifstream saved(reportPath);
    ASSERT_TRUE(saved.good());
    const string contents((istreambuf_iterator<char>(saved)),
                          istreambuf_iterator<char>());
    EXPECT_EQ(contents.find("section,metric,value,unit,period,details"), 0u);
    EXPECT_NE(contents.find("annualized_volatility"), string::npos);
    EXPECT_NE(contents.find("comparison,total_return"), string::npos);
    EXPECT_NE(contents.find("settings,confidence"), string::npos);
    saved.close();

    // Only the file report's regime threshold includes equality.
    config.alertLimits.maximumDailyVaR = report.summary.historicalVaR;
    config.alertLimits.maximumDrawdown = report.summary.maximumDrawdown;
    config.alertLimits.turbulentRegimeProbability = report.summary.turbulentRegimeProbability;
    const RiskReport equal = RiskEngine(config).run();
    ASSERT_EQ(equal.alerts.size(), 1u);
    EXPECT_EQ(equal.alerts.front().name, "turbulent_regime");
    EXPECT_EQ(std::remove(reportPath.c_str()), 0);
}

TEST(RiskEngine, ReportsFileWriteFailures) {
    const string missingParent =
        temporaryReportPath() + "/missing/report.csv";
    RiskReport report;
    EXPECT_THROW(RiskEngine::writeCsv(report, missingParent),
                 runtime_error);
}

TEST(RiskEngine, RejectsIncompleteOrInvalidConfiguration) {
    RiskEngineConfig config;
    config.dataFile = "prices.csv";
    config.reportFile = "report.csv";
    config.symbols = {"A"};
    config.weights = {1.0};
    config.comparisonStartDate = Date::parse("2025-01-01");
    EXPECT_THROW((void)RiskEngine(config), invalid_argument);

    config.comparisonStartDate.reset();
    config.confidence = 1.2;
    EXPECT_THROW((void)RiskEngine(config), invalid_argument);
}

TEST(RiskEngine, MatchesSymbolsAndRebalancesFromInitialWealth) {
    std::istringstream csv("date,B,A\n2025-01-01,100,100\n2025-01-02,110,90\n"
                           "2025-01-03,99,99\n2025-01-04,99,99\n");
    const auto data = MarketData::fromCsv(csv);
    RiskConfig c;
    c.paths = 100;
    const auto result = RiskEngine::run(data, Portfolio({"A", "B"}, {0.75, 0.25}), c);
    EXPECT_EQ(result.asOfDate.toString(), "2025-01-04");
    ASSERT_EQ(result.portfolioReturns.size(), 3u);
    EXPECT_NEAR(result.portfolioReturns[0], -0.05, 1e-12);
    EXPECT_NEAR(result.portfolioReturns[1], 0.05, 1e-12);
    EXPECT_NEAR(result.at("max_drawdown").value.value(), 0.05, 1e-12);
    EXPECT_NEAR(result.at("volatility").value.value(), 0.05, 1e-12);
    EXPECT_NEAR(result.at("risk_contribution", "A").value.value() +
                result.at("risk_contribution", "B").value.value(), 0.05, 1e-12);
    EXPECT_TRUE(result.at("monte_carlo_var").value.has_value());
    EXPECT_THROW(result.at("heston_var"), std::out_of_range);
    EXPECT_THROW(RiskEngine::run(data, Portfolio({"Z"}, {1}), c), std::out_of_range);
}

TEST(RiskEngine, PreservesAvailableMetricsWithShortHistory) {
    std::istringstream csv("date,A\n2025-01-01,100\n2025-01-02,90\n");
    RiskConfig c;
    c.evtThreshold = 0.05;
    c.paths = 10;
    c.heston = HestonConfig{{0, 1, 0.04, 0.1, 0, 0.04}, 1.0 / 252};
    const auto result = RiskEngine::run(MarketData::fromCsv(csv), Portfolio({"A"}, {1}), c);
    EXPECT_NEAR(result.at("historical_var").value.value(), 0.1, 1e-12);
    EXPECT_TRUE(result.at("heston_var").value.has_value());
    for (auto name : {"volatility", "parametric_var", "monte_carlo_var",
                      "high_vol_probability", "garch_volatility", "evt_cvar"}) {
        EXPECT_FALSE(result.at(name).value.has_value());
        EXPECT_FALSE(result.at(name).note.empty());
    }
}

TEST(RiskEngine, BothInterfacesAgreeOnFullSampleAndKeepDistinctCsvFormats) {
    RiskEngineConfig file;
    file.dataFile = QRE_SAMPLE_DATA;
    file.reportFile = temporaryReportPath();
    file.symbols = {"BANK", "TECH"};
    file.weights = {0.4, 0.6};
    file.confidence = 95;
    const auto report = RiskEngine(file).run();
    ifstream saved(file.reportFile);
    string header;
    getline(saved, header);
    saved.close();
    EXPECT_EQ(std::remove(file.reportFile.c_str()), 0);
    EXPECT_EQ(header, "section,metric,value,unit,period,details");

    const auto data = MarketData::fromFile(file.dataFile);
    const auto result = RiskEngine::run(data, Portfolio(file.symbols, file.weights), RiskConfig{});
    EXPECT_EQ(report.summary.endDate, result.asOfDate);
    EXPECT_EQ(report.summary.observations, result.portfolioReturns.size());
    EXPECT_NEAR(report.summary.dailyVolatility, result.at("volatility").value.value(), 1e-12);
    EXPECT_NEAR(report.summary.historicalVaR, result.at("historical_var").value.value(), 1e-12);
    EXPECT_NEAR(report.summary.historicalCVaR, result.at("historical_cvar").value.value(), 1e-12);
    EXPECT_NEAR(report.summary.maximumDrawdown, result.at("max_drawdown").value.value(), 1e-12);
    EXPECT_NEAR(report.summary.turbulentRegimeProbability,
                result.at("high_vol_probability").value.value(), 1e-12);
    ostringstream output;
    RiskReport::writeCsv(output, result);
    EXPECT_EQ(output.str().find("as_of_date,metric,scope,value,status,note\n"), 0u);
}
