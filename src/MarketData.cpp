#include "qre/MarketData.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <istream>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace qre {
namespace {

struct Row {
    Date date;
    vector<double> values;  // NaN marks a missing price
};

string trim(const string& s) {
    const auto first = s.find_first_not_of(" \t\r");
    if (first == string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

// Keeps trailing empty fields. Quoted fields are deliberately unsupported.
vector<string> split(const string& line) {
    vector<string> out;
    size_t start = 0;
    while (true) {
        const auto comma = line.find(',', start);
        if (comma == string::npos) {
            out.push_back(trim(line.substr(start)));
            return out;
        }
        out.push_back(trim(line.substr(start, comma - start)));
        start = comma + 1;
    }
}

double parsePrice(const string& field, size_t lineNo) {
    if (field.empty() || field == "NA" || field == "NaN" || field == "null") {
        return numeric_limits<double>::quiet_NaN();
    }
    istringstream ss(field);
    ss.imbue(locale::classic());
    double value = 0.0;
    if (!(ss >> value) || !(ss >> ws).eof() || !isfinite(value) || value <= 0.0) {
        throw runtime_error("line " + to_string(lineNo) + ": invalid price '" + field + "'");
    }
    return value;
}

}  // namespace

MarketData MarketData::fromFile(const string& path, MissingPolicy policy) {
    ifstream in(path);
    if (!in) throw runtime_error("cannot open file: " + path);
    return fromCsv(in, policy);
}

MarketData MarketData::fromCsv(istream& in, MissingPolicy policy) {
    MarketData data;
    string line;
    if (!getline(in, line)) throw runtime_error("empty CSV");

    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        line.erase(0, 3);
    }
    auto header = split(line);
    if (header.size() < 2 || header[0] != "date") {
        throw runtime_error("header must be: date,SYM1,...");
    }
    data.symbols_.assign(header.begin() + 1, header.end());
    const set<string> unique(data.symbols_.begin(), data.symbols_.end());
    if (unique.size() != data.symbols_.size() || unique.count("") != 0) {
        throw runtime_error("symbols must be non-empty and unique");
    }
    const size_t assets = data.symbols_.size();

    vector<Row> rows;
    size_t lineNo = 1;
    while (getline(in, line)) {
        ++lineNo;
        if (trim(line).empty()) continue;
        const auto fields = split(line);
        if (fields.size() != assets + 1) {
            throw runtime_error("line " + to_string(lineNo) + ": wrong column count");
        }
        Row row;
        try {
            row.date = Date::parse(fields[0]);
        } catch (const invalid_argument& e) {
            throw runtime_error("line " + to_string(lineNo) + ": " + e.what());
        }
        row.values.reserve(assets);
        for (size_t a = 0; a < assets; ++a) {
            row.values.push_back(parsePrice(fields[a + 1], lineNo));
        }
        rows.push_back(move(row));
    }
    data.report_.rowsRead = rows.size();

    const auto byDate = [](const Row& a, const Row& b) { return a.date < b.date; };
    if (!is_sorted(rows.begin(), rows.end(), byDate)) {
        sort(rows.begin(), rows.end(), byDate);
        data.report_.warnings.push_back("input was not in date order; sorted");
    }
    for (size_t i = 1; i < rows.size(); ++i) {
        if (rows[i].date == rows[i - 1].date) {
            throw runtime_error("duplicate date: " + rows[i].date.toString());
        }
    }

    data.prices_.resize(assets);
    for (const Row& row : rows) {
        vector<double> values = row.values;
        size_t filled = 0;
        bool usable = true;
        for (size_t a = 0; a < assets; ++a) {
            if (!isnan(values[a])) continue;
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
        for (size_t a = 0; a < assets; ++a) data.prices_[a].push_back(values[a]);
    }
    if (data.dates_.size() < 2) {
        throw runtime_error("need at least two usable price rows");
    }
    return data;
}

const vector<double>& MarketData::prices(const string& symbol) const {
    const auto it = find(symbols_.begin(), symbols_.end(), symbol);
    if (it == symbols_.end()) throw out_of_range("unknown symbol: " + symbol);
    return prices_[static_cast<size_t>(it - symbols_.begin())];
}

}  // namespace qre
