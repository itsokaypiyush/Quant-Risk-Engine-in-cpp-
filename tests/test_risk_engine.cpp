#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>

#include "qre/RiskEngine.hpp"

using namespace qre;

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
