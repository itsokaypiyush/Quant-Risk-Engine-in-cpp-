#pragma once

#include <cstddef>
#include <istream>
#include <string>
#include <vector>

#include "qre/Date.hpp"

using namespace std;

namespace qre {

// Choose how to handle an incomplete row in the CSV.
enum class MissingPolicy {
    DropRow,      // Remove the entire date if any price is missing.
    ForwardFill   // Use the latest known price for each missing value.
};

// Summary of the data loaded from the CSV file.
struct LoadReport {
    size_t rowsRead{0};
    size_t rowsDropped{0};
    size_t valuesFilled{0};
    vector<string> warnings;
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
    static MarketData fromCsv(istream& input,
                              MissingPolicy policy = MissingPolicy::DropRow);

    static MarketData fromFile(const string& path,
                               MissingPolicy policy = MissingPolicy::DropRow);

    const vector<string>& symbols() const noexcept { return symbols_; }
    const vector<Date>& dates() const noexcept { return dates_; }
    const vector<double>& prices(const string& symbol) const;

    size_t size() const noexcept { return dates_.size(); }
    const LoadReport& report() const noexcept { return report_; }

private:
    MarketData() = default;

    vector<string> symbols_;
    vector<Date> dates_;
    vector<vector<double>> prices_; // prices_[asset][time]
    LoadReport report_;
};

}  // namespace qre
