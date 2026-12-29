#include "Prices.hpp"
#include "Service.hpp"
#include <httplib.h>

#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <string>

namespace {
void send(httplib::Response& res, const riskforge::Response& response) {
    res.status = response.status;
    res.set_header("Cache-Control", "no-store");
    res.set_content(response.body, "application/json");
}

bool jsonType(const httplib::Request& req) {
    auto type = req.get_header_value("Content-Type");
    type = type.substr(0, type.find(';'));
    while (!type.empty() && type.back() == ' ') type.pop_back();
    std::transform(type.begin(), type.end(), type.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return type == "application/json";
}
}  // namespace

int main(int argc, char** argv) {
    try {
        const bool container = argc == 2 && std::string(argv[1]) == "--container";
        const bool dynamic = argc == 2 && std::string(argv[1]) == "--ephemeral";
        if (argc != 1 && !container && !dynamic) {
            std::cerr << "Usage: riskforge_api [--ephemeral | --container]\n";
            return 1;
        }
        riskforge::SampleProvider sample("data/sample_prices.csv");
        httplib::Server server;
        server.new_task_queue = [] { return new httplib::ThreadPool(2, 2, 8); };
        server.set_payload_max_length(65536);
        server.set_read_timeout(5);
        server.set_write_timeout(5);
        server.set_keep_alive_max_count(10);
        server.Get("/healthz", [](const httplib::Request&, httplib::Response& res) {
            send(res, {200, R"({"status":"ok","source":"synthetic"})"});
        });
        const auto route = [&](const char* path, bool rolling) {
            server.Post(path, [&, rolling](const httplib::Request& req, httplib::Response& res) {
                if (!jsonType(req)) {
                    send(res, riskforge::error(400, "INVALID_REQUEST", "Expected application/json"));
                    return;
                }
                send(res, riskforge::handle(sample, req.body, rolling));
            });
        };
        route("/api/v1/analyses", false);
        route("/api/v1/backtests", true);
        server.set_error_handler([](const httplib::Request&, httplib::Response& res) {
            if (res.get_header_value("Content-Type") == "application/json") return;
            if (res.status == 413) send(res, riskforge::error(413, "REQUEST_TOO_LARGE", "Body too large"));
            else send(res, riskforge::error(res.status, "INVALID_REQUEST", "Request rejected"));
        });
        const std::string host = container ? "0.0.0.0" : "127.0.0.1";
        const int port = dynamic ? server.bind_to_any_port(host) :
            (server.bind_to_port(host, 8080) ? 8080 : -1);
        if (port <= 0) throw std::runtime_error("Could not bind API port");
        std::cout << "RiskForge synthetic API port " << port << std::endl;
        return server.listen_after_bind() ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "API startup failed: " << e.what() << '\n';
        return 1;
    }
}
