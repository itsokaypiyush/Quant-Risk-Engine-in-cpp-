#pragma once

#include <string>

namespace riskforge {
class Provider;
struct Response {
    int status;
    std::string body;
};

Response error(int status, const std::string& code, const std::string& message,
               const std::string& field = "");
Response handle(const Provider& provider, const std::string& body, bool backtest);
}  // namespace riskforge
