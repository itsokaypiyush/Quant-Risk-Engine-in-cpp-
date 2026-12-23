#include "qre/MarketData.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>

namespace qre {
namespace {

struct Row {
    Date date;
    std::vector<double> values;  // NaN marks a missing price
};

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

// Keeps trailing empty fields. Quoted fields are deliberately unsupported.
std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        const auto comma = line.find(',', start);
        if (comma == std::string::npos) {
            out.push_back(trim(line.substr(start)));
            return out;
        }
        out.push_back(trim(line.substr(start, comma - start)));
        start = comma + 1;
    }
}

double parsePrice(const std::string& field, std::size_t lineNo) {
    if (field.empty() || field == "NA" || field == "NaN" || field == "null") {
        return std::numeric_limits<double>::quiet_NaN();
    }
    std::istringstream ss(field);
    ss.imbue(std::locale::classic());
    double value = 0.0;
    if (!(ss >> value) || !(ss >> std::ws).eof() || !std::isfinite(value) || value <= 0.0) {
        throw std::runtime_error("line " + std::to_string(lineNo) + ": invalid price '" + field + "'");
    }
    return value;
}

}  // namespace

MarketData MarketData::fromFile(const std::string& path, MissingPolicy policy) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open file: " + path);
    return fromCsv(in, policy);
}

MarketData MarketData::fromCsv(std::istream& in, MissingPolicy policy) {
    MarketData data;
    std::string line;
    if (!std::getline(in, line)) throw std::runtime_error("empty CSV");

    auto header = split(line);
    if (header.size() < 2 || header[0] != "date") {
        throw std::runtime_error("header must be: date,SYM1,...");
    }
    data.symbols_.assign(header.begin() + 1, header.end());
    const std::set<std::string> unique(data.symbols_.begin(), data.symbols_.end());
    if (unique.size() != data.symbols_.size() || unique.count("") != 0) {
        throw std::runtime_error("symbols must be non-empty and unique");
    }
    const std::size_t assets = data.symbols_.size();

    std::vector<Row> rows;
    std::size_t lineNo = 1;
    while (std::getline(in, line)) {
        ++lineNo;
        if (trim(line).empty()) continue;
        const auto fields = split(line);
        if (fields.size() != assets + 1) {
            throw std::runtime_error("line " + std::to_string(lineNo) + ": wrong column count");
        }
        Row row;
        try {
            row.date = Date::parse(fields[0]);
        } catch (const std::invalid_argument& e) {
            throw std::runtime_error("line " + std::to_string(lineNo) + ": " + e.what());
        }
        row.values.reserve(assets);
        for (std::size_t a = 0; a < assets; ++a) {
            row.values.push_back(parsePrice(fields[a + 1], lineNo));
        }
        rows.push_back(std::move(row));
    }
    data.report_.rowsRead = rows.size();

    const auto byDate = [](const Row& a, const Row& b) { return a.date < b.date; };
    if (!std::is_sorted(rows.begin(), rows.end(), byDate)) {
        std::sort(rows.begin(), rows.end(), byDate);
        data.report_.warnings.push_back("input was not in date order; sorted");
    }
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (rows[i].date == rows[i - 1].date) {
            throw std::runtime_error("duplicate date: " + rows[i].date.toString());
        }
    }

    data.prices_.resize(assets);
    for (const Row& row : rows) {
        std::vector<double> values = row.values;
        std::size_t filled = 0;
        bool usable = true;
        for (std::size_t a = 0; a < assets; ++a) {
            if (!std::isnan(values[a])) continue;
            if (policy == MissingPolicy::ForwardFill && !data.prices_[a].empty()) {
                values[a] = data.prices_[a].back();
                ++filled;
            } else {
                usable = false;
            }
        }
        if (!usable) {
            ++data.report_.rowsDropped;
            continue;
        }
        data.report_.valuesFilled += filled;
        data.dates_.push_back(row.date);
        for (std::size_t a = 0; a < assets; ++a) data.prices_[a].push_back(values[a]);
    }
    if (data.dates_.size() < 2) {
        throw std::runtime_error("need at least two usable price rows");
    }
    return data;
}

const std::vector<double>& MarketData::prices(const std::string& symbol) const {
    const auto it = std::find(symbols_.begin(), symbols_.end(), symbol);
    if (it == symbols_.end()) throw std::out_of_range("unknown symbol: " + symbol);
    return prices_[static_cast<std::size_t>(it - symbols_.begin())];
}

}  // namespace qre
