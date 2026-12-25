#include <gtest/gtest.h>

#include <bits/stdc++.h>

#include "qre/MarketData.hpp"
#include "qre/ReturnCalculator.hpp"

using namespace qre;
using namespace std;

namespace {
MarketData load(const std::string& csv, MissingPolicy p = MissingPolicy::DropRow) {
    std::istringstream in(csv);
    return MarketData::fromCsv(in, p);
}
const char* kGap = "date,A,B\n2025-01-01,100,50\n2025-01-02,,51\n2025-01-03,99,52\n";
}  // namespace

TEST(Returns, SimpleMatchesHandCalculation) {
    const auto r = ReturnCalculator::compute({100, 110, 99}, ReturnType::Simple);
    ASSERT_EQ(r.size(), 2u);
    EXPECT_NEAR(r[0], 0.10, 1e-12);
    EXPECT_NEAR(r[1], -0.10, 1e-12);
}

TEST(Returns, LogMatchesKnownConstantsAndAdds) {
    const auto r = ReturnCalculator::compute({100, 110, 99}, ReturnType::Log);
    EXPECT_NEAR(r[0], 0.09531017980432487, 1e-12);
    EXPECT_NEAR(r[1], -0.10536051565782630, 1e-12);
    EXPECT_NEAR(r[0] + r[1], -0.01005033585350145, 1e-12);
}

TEST(Returns, RejectsBadInput) {
    EXPECT_THROW(ReturnCalculator::compute({100}, ReturnType::Simple), std::invalid_argument);
    EXPECT_THROW(ReturnCalculator::compute({100, 0}, ReturnType::Log), std::invalid_argument);
    EXPECT_THROW(ReturnCalculator::compute({100, std::nan("")}, ReturnType::Log), std::invalid_argument);
}

TEST(MarketData, DropRowRemovesIncompleteDates) {
    const auto d = load(kGap);
    EXPECT_EQ(d.size(), 2u);
    EXPECT_EQ(d.report().rowsDropped, 1u);
    EXPECT_DOUBLE_EQ(d.prices("B")[1], 52);
}

TEST(MarketData, ForwardFillCarriesLastPrice) {
    const auto d = load(kGap, MissingPolicy::ForwardFill);
    EXPECT_EQ(d.size(), 3u);
    EXPECT_EQ(d.report().valuesFilled, 1u);
    EXPECT_DOUBLE_EQ(d.prices("A")[1], 100);
}

TEST(MarketData, SortsByDate) {
    const auto d = load("date,A\n2025-01-02,101\n2025-01-01,100\n");
    EXPECT_DOUBLE_EQ(d.prices("A")[0], 100);
    EXPECT_EQ(d.report().warnings.size(), 1u);
}

TEST(MarketData, RejectsCorruptInput) {
    EXPECT_THROW(load(""), std::runtime_error);
    EXPECT_THROW(load("date,A,A\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-02-29,1\n2025-03-01,2\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-01-01,1\n2025-01-01,2\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-01-01,12abc\n2025-01-02,2\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-01-01,-5\n2025-01-02,2\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-01-01,1,2\n"), std::runtime_error);
    EXPECT_THROW(load("date,A\n2025-01-01,1\n"), std::runtime_error);
}

TEST(MarketData, UnknownSymbolThrows) {
    EXPECT_THROW(load(kGap).prices("Z"), std::out_of_range);
}
