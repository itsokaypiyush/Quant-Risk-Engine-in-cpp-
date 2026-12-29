#include <cstddef>
#include <exception>
#include <stdexcept>
#include <iostream>
#include <string>
#include <vector>

#include "qre/RiskEngine.hpp"
#include "qre/RiskReport.hpp"

int main(int argc, char** argv) {
    try {
        int arg = 1;
        const bool csv = arg < argc && std::string(argv[arg]) == "--csv";
        if (csv) ++arg;
        const bool sample = arg == argc;
        const auto data = qre::MarketData::fromFile(
            sample ? "data/sample_prices.csv" : argv[arg++]);
        std::vector<std::string> symbols;
        std::vector<double> weights;
        if (sample) {
            symbols = {"INDEX", "TECH", "BANK", "ENERGY"};
            weights = {0.4, 0.3, 0.2, 0.1};
        } else if (arg == argc) {
            symbols = data.symbols();
            weights.assign(symbols.size(), 1.0 / static_cast<double>(symbols.size()));
        } else {
            for (; arg < argc; ++arg) {
                const std::string entry = argv[arg];
                const auto pos = entry.rfind('=');
                if (pos == std::string::npos) {
                    throw std::invalid_argument("expected SYMBOL=weight");
                }
                const auto number = entry.substr(pos + 1);
                std::size_t used = 0;
                const double weight = std::stod(number, &used);
                if (used != number.size()) throw std::invalid_argument("invalid weight");
                symbols.push_back(entry.substr(0, pos));
                weights.push_back(weight);
            }
        }
        const qre::Portfolio portfolio(symbols, weights);
        qre::RiskConfig config;
        if (sample) config.evtThreshold = 0.01;
        const auto result = qre::RiskEngine::run(data, portfolio, config);
        if (csv) {
            qre::RiskReport::writeCsv(std::cout, result);
            return 0;
        }
        if (sample) std::cout << "Synthetic sample prices\n";
        std::cout << "As of " << result.asOfDate.toString() << " | " << data.size()
                  << " rows (" << data.report().rowsDropped << " dropped)\n";
        for (const auto& metric : result.metrics) {
            std::cout << metric.scope << " " << metric.name << "  ";
            if (metric.value) std::cout << *metric.value;
            else std::cout << "unavailable (" << metric.note << ")";
            std::cout << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
