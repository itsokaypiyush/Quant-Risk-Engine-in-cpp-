#pragma once

#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>
#include "qre/MarketData.hpp"

namespace riskforge {
using Json = nlohmann::json;

struct Failure : std::runtime_error {
    int status;
    std::string code;
    std::string field;
    Failure(int status, const std::string& code, const std::string& message,
            const std::string& field = "")
        : std::runtime_error(message), status(status), code(code), field(field) {}
};

// Keep portfolio weights and model settings out of provider requests.
struct Query {
    std::string start, end, revision;
    std::vector<std::string> symbols;
};

class Provider {
public:
    virtual ~Provider() = default;
    virtual Json fetch(const Query& query) const = 0;
};

class SampleProvider final : public Provider {
public:
    explicit SampleProvider(const std::string& file);
    Json fetch(const Query& query) const override;
private:
    std::vector<Json> rows_;
};

struct Window {
    qre::MarketData data;
    std::vector<std::string> dropped;
    std::string revision, source;
};

Json parseProviderBody(const std::string& body);
Window align(const Query& query, const Json& response);
}  // namespace riskforge
