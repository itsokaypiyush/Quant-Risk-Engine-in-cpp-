#include "qre/RiskReport.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <ostream>
#include <string>
#include <vector>
#include <sstream>
#include <stdexcept>

namespace qre {
namespace {
std::string escape(const std::string& text) {
    if (text.find_first_of(",\"\r\n") == std::string::npos) return text;
    std::string quoted = "\"";
    for (char c : text) {
        if (c == '"') quoted += '"';
        quoted += c;
    }
    return quoted + '"';
}
}  // namespace

void RiskReport::writeCsv(std::ostream& output, const RiskResult& result) {
    std::ostringstream csv;
    csv.imbue(std::locale::classic());
    csv << std::setprecision(std::numeric_limits<double>::max_digits10)
        << "as_of_date,metric,scope,value,status,note\n";
    const auto date = result.asOfDate.toString();
    for (const auto& m : result.metrics) {
        csv << date << ',' << escape(m.name) << ',' << escape(m.scope) << ',';
        if (m.value) csv << *m.value;
        csv << (m.value ? ",ok," : ",unavailable,") << escape(m.note) << '\n';
    }
    if (!(output << csv.str())) throw std::runtime_error("cannot write risk report");
}

std::vector<Alert> RiskReport::evaluateAlerts(
    const RiskResult& result, const std::map<std::string, double>& limits) {
    std::vector<Alert> alerts;
    for (const auto& [name, limit] : limits) {
        if (!std::isfinite(limit)) throw std::invalid_argument("non-finite alert limit");
        const auto& metric = result.at(name);
        if (metric.value && *metric.value > limit) {
            alerts.push_back({name, *metric.value, limit, result.asOfDate});
        }
    }
    return alerts;
}

}  // namespace qre
