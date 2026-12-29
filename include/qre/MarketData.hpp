#pragma once

#include <cstddef>
#include <istream>
#include <string>
#include <vector>

#include "qre/Date.hpp"

namespace qre {

// Choose how to handle an incomplete row in the CSV.
enum class MissingPolicy {
    DropRow,      // Remove the entire date if any price is missing.
    ForwardFill   // Use the latest known price for each missing value.
};

// Summary of the data loaded from the CSV file.
struct LoadReport {
    std::size_t rowsRead{0};
    std::size_t rowsDropped{0};
    std::size_t valuesFilled{0};
    std::vector<std::string> warnings;
};

// Stores an immutable, date-aligned price history.
// Prices are kept in columns: one vector contains all prices for one asset.
class MarketData {
public:
    // CSV layout:
    // date,SYM1,SYM2,...
    //
    // Empty fields, "NA", "NaN", and "null" represent missing prices.
    // Bad headers, dates, symbols, or prices throw runtime_error.
    static MarketData fromCsv(std::istream& input,
                              MissingPolicy policy = MissingPolicy::DropRow);

    static MarketData fromFile(const std::string& path,
                               MissingPolicy policy = MissingPolicy::DropRow);

    const std::vector<std::string>& symbols() const noexcept { return symbols_; }
    const std::vector<Date>& dates() const noexcept { return dates_; }
    const std::vector<double>& prices(const std::string& symbol) const;

    std::size_t size() const noexcept { return dates_.size(); }
    const LoadReport& report() const noexcept { return report_; }

private:
    MarketData() = default;

    std::vector<std::string> symbols_;
    std::vector<Date> dates_;
    std::vector<std::vector<double>> prices_; // prices_[asset][time]
    LoadReport report_;
};

}  // namespace qre
