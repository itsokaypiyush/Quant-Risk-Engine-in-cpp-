#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "qre/Backtest.hpp"

using namespace qre;

TEST(Backtest, KupiecHandlesBothEndpointsAndRejectsInvalidCounts) {
    const auto five = Backtest::kupiec(250, 5, 0.01);
    EXPECT_NEAR(five.likelihoodRatio, 1.956810, 1e-5);
    EXPECT_FALSE(five.rejectAtFivePercent);
    const auto zero = Backtest::kupiec(250, 0, 0.01);
    EXPECT_NEAR(zero.likelihoodRatio, 5.025168, 1e-5);
    EXPECT_TRUE(zero.rejectAtFivePercent);
    EXPECT_NEAR(Backtest::kupiec(250, 250, 0.01).likelihoodRatio,
                -500 * std::log(0.01), 1e-10);
    EXPECT_THROW(Backtest::kupiec(0, 0, 0.01), std::invalid_argument);
    EXPECT_THROW(Backtest::kupiec(2, 3, 0.01), std::invalid_argument);
}

TEST(Backtest, RollsWindowAndUsesStrictExceedance) {
    BacktestConfig c;
    c.window = 2;
    c.confidence = 50;
    const auto result = Backtest::run({-0.5, 0, -0.25, -0.25}, c);
    ASSERT_EQ(result.forecasts.size(), 2u);
    EXPECT_EQ(result.forecasts[0].index, 2u);
    EXPECT_EQ(result.forecasts[0].valueAtRisk, 0.25);
    EXPECT_FALSE(result.forecasts[0].exceeded);
    EXPECT_EQ(result.forecasts[1].valueAtRisk, 0.125);
    EXPECT_TRUE(result.forecasts[1].exceeded);
    EXPECT_EQ(result.exceedances, 1u);
}

TEST(Backtest, NoCurrentOrFutureDataEntersAnyForecastModel) {
    std::vector<double> returns;
    for (int i = 0; i < 44; ++i) {
        returns.push_back((i % 9 < 4 ? 0.01 : 0.03) * std::sin(1.7 * i));
    }
    auto changed = returns;
    changed[42] = -0.8;
    changed[43] = 0.8;
    BacktestConfig c;
    c.window = 40;
    c.arch = ArchParameters{0.0001, 0.15};
    for (auto model : {VaRModel::Historical, VaRModel::Parametric, VaRModel::Ewma,
                       VaRModel::Arch, VaRModel::Garch, VaRModel::Hmm}) {
        c.model = model;
        const auto a = Backtest::run(returns, c);
        const auto b = Backtest::run(changed, c);
        ASSERT_EQ(a.forecasts.size(), 4u);
        ASSERT_EQ(b.forecasts.size(), 4u);
        for (int i = 0; i <= 2; ++i) {
            EXPECT_EQ(a.forecasts[i].valueAtRisk, b.forecasts[i].valueAtRisk);
        }
        EXPECT_TRUE(b.forecasts[2].exceeded);
    }
}
