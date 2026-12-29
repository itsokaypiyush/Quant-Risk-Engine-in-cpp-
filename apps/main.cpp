#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "qre/RiskEngine.hpp"

int main(int argc, char** argv) {
    try {
        const auto data = qre::MarketData::fromFile(
            argc > 1 ? argv[1] : "data/sample_prices.csv");
        const qre::Portfolio portfolio({"INDEX", "TECH", "BANK", "ENERGY"},
                                       {0.4, 0.3, 0.2, 0.1});
        qre::RiskConfig config;
        config.evtThreshold = 0.01;
        const auto result = qre::RiskEngine::run(data, portfolio, config);
        if (argc == 1) std::cout << "Synthetic sample prices\n";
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
