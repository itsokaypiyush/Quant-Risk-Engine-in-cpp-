#pragma once
#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

#include "qre/Date.hpp"

namespace qre {

enum class MissingPolicy {
    DropRow,      // discard any date with a missing price
    ForwardFill   // carry the last observed price forward
};

struct LoadReport {
    std::size_t rowsRead{0};
    std::size_t rowsDropped{0};
    std::size_t valuesFilled{0};
    std::vector<std::string> warnings;
};

// Immutable, date-aligned price history. Prices are stored column-wise
// (one contiguous vector per asset) because analytics scan one series at a time.
class MarketData {
public:
    // CSV layout: date,SYM1,SYM2,...  Empty, "NA", "NaN" or "null" mean missing.
    // Structural errors (bad header, bad date, duplicate date, non-numeric or
    // non-positive price) throw std::runtime_error: bad data must not pass silently.
    static MarketData fromCsv(std::istream& in, MissingPolicy policy = MissingPolicy::DropRow);
    static MarketData fromFile(const std::string& path, MissingPolicy policy = MissingPolicy::DropRow);

    const std::vector<std::string>& symbols() const noexcept { return symbols_; }
    const std::vector<Date>& dates() const noexcept { return dates_; }
    const std::vector<double>& prices(const std::string& symbol) const;
    std::size_t size() const noexcept { return dates_.size(); }
    const LoadReport& report() const noexcept { return report_; }

private:
    MarketData() = default;

    std::vector<std::string> symbols_;
    std::vector<Date> dates_;
    std::vector<std::vector<double>> prices_;  // prices_[asset][time]
    LoadReport report_;
};

}  // namespace qre
