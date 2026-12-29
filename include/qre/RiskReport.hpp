#pragma once

#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "qre/RiskEngine.hpp"

namespace qre {

struct Alert {
    std::string metric;
    double value;
    double limit;
    Date date;
};

class RiskReport {
public:
    static void writeCsv(std::ostream& output, const RiskResult& result);
    // Keys are exact portfolio metric names, e.g. historical_var.
    static std::vector<Alert> alerts(const RiskResult& result,
                                     const std::map<std::string, double>& limits);
};

}  // namespace qre
