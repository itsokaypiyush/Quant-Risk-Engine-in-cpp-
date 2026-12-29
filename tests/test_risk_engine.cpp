#include <gtest/gtest.h>

#include <bits/stdc++.h>

#include "qre/RiskEngine.hpp"

using namespace qre;
using namespace std;

namespace {

filesystem::path sampleDataPath() {
    const filesystem::path relative("data/sample_prices.csv");
    if (filesystem::exists(relative)) {
        return filesystem::absolute(relative);
    }
    const filesystem::path fromBuild =
        filesystem::current_path().parent_path() / relative;
    if (filesystem::exists(fromBuild)) {
        return fromBuild;
    }
    throw runtime_error("cannot locate data/sample_prices.csv");
}

filesystem::path temporaryReportPath() {
    const auto stamp = chrono::steady_clock::now().time_since_epoch().count();
    return filesystem::temp_directory_path() /
           ("qre-risk-report-" + to_string(stamp) + ".csv");
}

}  // namespace

TEST(RiskEngine, RunsSampleDataWritesReportAndComparesPeriods) {
    const filesystem::path reportPath = temporaryReportPath();
    RiskEngineConfig config;
    config.dataFile = sampleDataPath().string();
    config.reportFile = reportPath.string();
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
    EXPECT_NE(contents.find("annualized_volatility"), string::npos);
    EXPECT_NE(contents.find("comparison,total_return"), string::npos);
    EXPECT_NE(contents.find("settings,confidence"), string::npos);
    saved.close();
    filesystem::remove(reportPath);
}

TEST(RiskEngine, ReportsFileWriteFailures) {
    const filesystem::path missingParent =
        temporaryReportPath() / "missing" / "report.csv";
    RiskReport report;
    EXPECT_THROW(RiskEngine::writeCsv(report, missingParent.string()),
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
