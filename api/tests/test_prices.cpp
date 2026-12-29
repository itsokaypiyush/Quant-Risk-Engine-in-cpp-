#include <gtest/gtest.h>
#include "Prices.hpp"

using namespace riskforge;
namespace {
const Query query{"2023-03-10", "2023-03-15", "sample-v1", {"TECH", "BANK"}};

TEST(PriceAdapter, DropsOnlyRequestedGapsAndRetainsPrior) {
    SampleProvider sample(QRE_SAMPLE_DATA);
    const auto window = align(query, sample.fetch(query));
    ASSERT_EQ(window.data.size(), 4u);
    EXPECT_EQ(window.data.dates().front().toString(), "2023-03-09");
    EXPECT_EQ(window.dropped, std::vector<std::string>{"2023-03-13"});
    EXPECT_DOUBLE_EQ(window.data.prices("BANK")[2], 301.77);
    auto tech = query;
    tech.symbols.pop_back();
    EXPECT_EQ(align(tech, sample.fetch(tech)).data.size(), 5u);
}

TEST(PriceAdapter, RejectsMalformedProviderData) {
    const auto valid = SampleProvider(QRE_SAMPLE_DATA).fetch(query);
    auto bad = valid;
    bad["rows"][0]["prices"].erase("BANK");
    EXPECT_THROW(align(query, bad), Failure);
    bad = valid;
    bad["prior"]["prices"]["TECH"] = nullptr;
    EXPECT_THROW(align(query, bad), Failure);
    bad = valid;
    bad["rows"][0]["prices"]["TECH"] = 0;
    EXPECT_THROW(align(query, bad), Failure);
    bad = valid;
    bad["revision"] = "different";
    EXPECT_THROW(align(query, bad), Failure);
    bad = valid;
    bad["rows"][1]["date"] = "2023-03-10";
    EXPECT_THROW(align(query, bad), Failure);
}

TEST(PriceAdapter, LastMissingQuoteMovesEffectiveDate) {
    auto prices = SampleProvider(QRE_SAMPLE_DATA).fetch(query);
    prices["rows"].back()["prices"]["BANK"] = nullptr;
    const auto result = align(query, prices);
    EXPECT_EQ(result.data.dates().back().toString(), "2023-03-14");
    EXPECT_EQ(result.dropped.size(), 2u);
}
}  // namespace
