#include <cstddef>
#include <exception>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "qre/RiskEngine.hpp"
#include "qre/RiskReport.hpp"

namespace {

std::vector<std::string> splitList(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string item; std::getline(in, item, ',');) out.push_back(item);
    return out;
}

double toNumber(const std::string& text) {
    std::size_t used = 0;
    double value = 0.0;
    try {
        value = std::stod(text, &used);
    } catch (const std::exception&) {
        used = 0;
    }
    if (used == 0 || used != text.size()) {
        throw std::invalid_argument("not a number: '" + text + "'");
    }
    return value;
}

qre::RiskEngineConfig parseArgs(int argc, char** argv) {
    std::map<std::string, std::string> args{
        {"--data", "data/sample_prices.csv"}, {"--report", "risk_report.csv"},
        {"--symbols", "TECH,BANK,ENERGY"},    {"--weights", "0.4,0.35,0.25"},
        {"--confidence", "0.95"},             {"--max-var", ""},
        {"--max-drawdown", ""}};
    for (int i = 1; i < argc; i += 2) {
        const auto it = args.find(argv[i]);
        if (it == args.end() || i + 1 >= argc) {
            throw std::invalid_argument(std::string("bad option: ") + argv[i]);
        }
        it->second = argv[i + 1];
    }

    qre::RiskEngineConfig config;
    config.dataFile = args["--data"];
    config.reportFile = args["--report"];
    config.symbols = splitList(args["--symbols"]);
    for (const auto& w : splitList(args["--weights"])) config.weights.push_back(toNumber(w));
    config.confidence = toNumber(args["--confidence"]);
    if (!args["--max-var"].empty()) {
        config.alertLimits.maximumDailyVaR = toNumber(args["--max-var"]);
    }
    if (!args["--max-drawdown"].empty()) {
        config.alertLimits.maximumDrawdown = toNumber(args["--max-drawdown"]);
    }
    return config;
}

void runModule7(int argc, char** argv) {
    const auto config = parseArgs(argc, argv);
    const auto report = qre::RiskEngine(config).run();
    if (config.dataFile == "data/sample_prices.csv") {
        std::cout << "Synthetic sample prices\n";
    }
    const auto& s = report.summary;
    std::cout << "Period: " << s.startDate.toString() << " to " << s.endDate.toString()
              << "\nAnnualised volatility: " << s.annualizedVolatility
              << "\nDaily VaR: " << s.historicalVaR
              << "\nDaily CVaR: " << s.historicalCVaR
              << "\nMaximum drawdown: " << s.maximumDrawdown
              << "\nSharpe ratio: " << s.sharpeRatio << "\n\nRisk share by asset:\n";
    for (const auto& a : report.assets) {
        std::cout << "  " << a.symbol << "  weight " << a.weight
                  << "  share of volatility " << a.percentOfPortfolioVolatility << '\n';
    }
    for (const auto& alert : report.alerts) {
        std::cout << "ALERT " << alert.name << ": " << alert.message << '\n';
    }
    std::cout << "\nReport written to " << config.reportFile << '\n';
}

void runAnalytics(int argc, char** argv) {
    int arg = 1;
    const bool csv = arg < argc && std::string(argv[arg]) == "--csv";
    if (csv || std::string(argv[arg]) == "--summary") ++arg;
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
            symbols.push_back(entry.substr(0, pos));
            weights.push_back(toNumber(entry.substr(pos + 1)));
        }
    }
    const qre::Portfolio portfolio(symbols, weights);
    qre::RiskConfig config;
    if (sample) config.evtThreshold = 0.01;
    const auto result = qre::RiskEngine::run(data, portfolio, config);
    if (csv) {
        qre::RiskReport::writeCsv(std::cout, result);
        return;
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
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const std::string first = argc > 1 ? argv[1] : "";
        if (argc == 1 || (first.rfind("--", 0) == 0 &&
                          first != "--csv" && first != "--summary")) {
            runModule7(argc, argv);
        } else {
            runAnalytics(argc, argv);
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
