#include "Prices.hpp"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace riskforge {
namespace {
void check(bool ok) {
    if (!ok) throw Failure(502, "INVALID_PROVIDER_RESPONSE", "Invalid price window");
}

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> fields;
    std::istringstream input(line);
    for (std::string field; std::getline(input, field, ',');) fields.push_back(field);
    if (!line.empty() && line.back() == ',') fields.emplace_back();
    return fields;
}
}  // namespace

// Load the fixed synthetic snapshot once. Preserve gaps until symbols are selected.
SampleProvider::SampleProvider(const std::string& file) {
    std::ifstream in(file);
    std::string line;
    if (!std::getline(in, line) || line.empty()) throw std::runtime_error("Cannot load sample prices");
    if (line.back() == '\r') line.pop_back();
    const auto names = split(line);
    check(names.size() > 1 && names[0] == "date");
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto fields = split(line);
        check(fields.size() == names.size());
        qre::Date::parse(fields[0]);
        check(rows_.empty() || rows_.back().at("date") < fields[0]);
        Json prices = Json::object();
        for (std::size_t i = 1; i < fields.size(); ++i) {
            if (fields[i].empty()) prices[names[i]] = nullptr;
            else prices[names[i]] = Json::parse(fields[i]);
        }
        rows_.push_back({{"date", fields[0]}, {"prices", prices}});
    }
    check(!in.bad() && !rows_.empty());
}

Json SampleProvider::fetch(const Query& q) const {
    if (!q.revision.empty() && q.revision != "sample-v1")
        throw Failure(404, "UNKNOWN_REVISION", "Unknown price revision", "revision");
    for (const auto& symbol : q.symbols) {
        if (!rows_.front().at("prices").contains(symbol))
            throw Failure(404, "UNKNOWN_SYMBOL", "No matching symbol", "weights");
    }
    if (rows_.back().at("date") < q.end)
        throw Failure(503, "DATA_NOT_READY", "Date beyond sample coverage", "end");
    Json prior;
    Json rows = Json::array();
    for (const auto& row : rows_) {
        const auto& date = row.at("date");
        if (date > q.end) break;
        Json prices = Json::object();
        bool complete = true;
        for (const auto& symbol : q.symbols) {
            prices[symbol] = row.at("prices").at(symbol);
            if (prices[symbol].is_null()) complete = false;
        }
        if (date < q.start) {
            if (complete) prior = {{"date", date}, {"prices", prices}};
        } else {
            rows.push_back({{"date", date}, {"prices", prices}});
        }
    }
    if (prior.is_null()) throw Failure(422, "NO_PRIOR_PRICE", "Missing prior close", "start");
    return {{"revision", "sample-v1"}, {"source", "synthetic"}, {"calendar", "sample-weekdays"},
            {"basis", "synthetic"}, {"currency", "XXX"}, {"prior", prior}, {"rows", rows}};
}

Window align(const Query& q, const Json& response) {
    try {
        const auto revision = response.at("revision").get<std::string>();
        const auto source = response.at("source").get<std::string>();
        check(!revision.empty() && (q.revision.empty() || revision == q.revision));
        if (source == "market") {
            check(response.at("currency") == "INR" && response.at("calendar") == "XNSE" &&
                  response.at("basis") == "split_dividend_adjusted_close");
        } else {
            check(source == "synthetic" && response.at("currency") == "XXX" &&
                  response.at("basis") == "synthetic" && response.at("calendar") == "sample-weekdays");
        }
        const auto& rows = response.at("rows");
        check(rows.is_array() && rows.size() <= 1000);
        std::ostringstream csv;
        csv.imbue(std::locale::classic());
        csv << std::setprecision(std::numeric_limits<double>::max_digits10) << "date";
        for (const auto& s : q.symbols) csv << ',' << s;
        csv << '\n';
        std::vector<std::string> dropped;
        std::string previous;
        const auto append = [&](const Json& row, bool prior) {
            const auto date = row.at("date").get<std::string>();
            qre::Date::parse(date);
            check(date > previous && (prior ? date < q.start : date >= q.start && date <= q.end));
            previous = date;
            const auto& prices = row.at("prices");
            check(prices.is_object() && prices.size() == q.symbols.size());
            csv << date;
            bool gap = false;
            for (const auto& s : q.symbols) {
                const auto& cell = prices.at(s);
                csv << ',';
                if (cell.is_null()) {
                    check(!prior);
                    gap = true;
                } else {
                    check(cell.is_number());
                    const double value = cell.get<double>();
                    check(std::isfinite(value) && value > 0);
                    csv << value;
                }
            }
            if (gap) dropped.push_back(date);
            csv << '\n';
        };
        append(response.at("prior"), true);
        for (const auto& row : rows) append(row, false);
        if (dropped.size() == rows.size())
            throw Failure(422, "INSUFFICIENT_HISTORY", "No complete observations");
        std::istringstream stream(csv.str());
        return {qre::MarketData::fromCsv(stream), dropped, revision, source};
    } catch (const Failure&) {
        throw;
    } catch (const std::exception&) {
        throw Failure(502, "INVALID_PROVIDER_RESPONSE", "Invalid price window");
    }
}
}  // namespace riskforge
