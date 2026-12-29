#include <exception>
#include <iostream>

#include "qre/MarketData.hpp"
#include "qre/ReturnCalculator.hpp"

using namespace std;

int main(int argc, char** argv) {
    try {
        const auto data = qre::MarketData::fromFile(argc > 1 ? argv[1] : "data/sample_prices.csv");
        cout << "rows: " << data.size() << " (dropped " << data.report().rowsDropped << ")\n";
        for (const auto& s : data.symbols()) {
            const auto r = qre::ReturnCalculator::compute(data.prices(s), qre::ReturnType::Log);
            cout << s << " last log return: " << r.back() << '\n';
        }
    } catch (const exception& e) {
        cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
