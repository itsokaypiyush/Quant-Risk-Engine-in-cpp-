#include <gtest/gtest.h>

#include <map>
#include <optional>
#include <sstream>
#include <string>

#include "qre/RiskReport.hpp"

using namespace qre;

TEST(RiskReport, QuotesCsvAndLeavesMissingValuesEmpty) {
    RiskResult result{{2025, 1, 3}, {}, {
        {"weight", "A,\"B", 0.25, {}},
        {"evt_var", "PORTFOLIO", std::nullopt, "too few,\n\"losses\""}}};
    std::ostringstream output;
    RiskReport::writeCsv(output, result);
    EXPECT_EQ(output.str(),
              "as_of_date,metric,scope,value,status,note\n"
              "2025-01-03,weight,\"A,\"\"B\",0.25,ok,\n"
              "2025-01-03,evt_var,PORTFOLIO,,unavailable,\"too few,\n\"\"losses\"\"\"\n");
}

TEST(RiskReport, AlertsOnlyAboveLimitsAndSkipsUnavailableValues) {
    RiskResult result{{2025, 1, 3}, {}, {}};
    std::map<std::string, double> limits;
    for (auto name : {"historical_var", "historical_cvar", "volatility",
                      "max_drawdown", "high_vol_probability"}) {
        result.metrics.push_back({name, "PORTFOLIO", 0.25, {}});
        limits[name] = 0.25;
    }
    EXPECT_TRUE(RiskReport::evaluateAlerts(result, limits).empty());
    result.metrics[0].value = 0.26;
    result.metrics[1].value = 0.24;
    result.metrics[2].value.reset();
    const auto alerts = RiskReport::evaluateAlerts(result, limits);
    ASSERT_EQ(alerts.size(), 1u);
    EXPECT_EQ(alerts[0].metric, "historical_var");
    EXPECT_EQ(alerts[0].date, result.asOfDate);
    EXPECT_EQ(alerts[0].value, 0.26);
    EXPECT_EQ(alerts[0].limit, 0.25);
}
