#include "Access.hpp"
#include <atomic>
#include "Prices.hpp"
#include "Service.hpp"
#include <httplib.h>

#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <memory>
#include <map>
#include <charconv>
#include <string>

namespace {
// Local staging is opt-in. No caller-supplied host, URL or portfolio data.
class StagingProvider final : public riskforge::Provider {
public:
    StagingProvider(int port, std::string source, std::string token)
        : port_(port), source_(std::move(source)), token_(std::move(token)) {}

    riskforge::Json fetch(const riskforge::Query& q) const override {
        using namespace riskforge;
        Json request{{"symbols", q.symbols}, {"start", q.start}, {"end", q.end}};
        if (!q.revision.empty()) request["revision"] = q.revision;
        httplib::Client client("127.0.0.1", port_);
        if (!token_.empty()) client.set_bearer_token_auth(token_);
        client.set_connection_timeout(1);
        client.set_write_timeout(2);
        client.set_read_timeout(3);
        client.set_max_timeout(5000);
        client.set_follow_location(false);
        client.set_decompress(false);
        client.set_payload_max_length(4 * 1024 * 1024);
        auto reply = client.Post("/internal/v1/price-windows", request.dump(), "application/json");
        const Failure invalid(502, "INVALID_PROVIDER_RESPONSE", "Invalid price response");
        if (!reply) {
            if (reply.error() == httplib::Error::Timeout ||
                reply.error() == httplib::Error::ConnectionTimeout)
                throw Failure(504, "PROVIDER_TIMEOUT", "Price provider timed out");
            if (reply.error() == httplib::Error::ExceedMaxPayloadSize) throw invalid;
            throw Failure(503, "PROVIDER_UNAVAILABLE", "Price provider unavailable");
        }
        if (reply->status == 504) throw Failure(504, "PROVIDER_TIMEOUT", "Price provider timed out");
        if (reply->status == 401 || reply->status == 403)
            throw Failure(503, "PROVIDER_UNAVAILABLE", "Price provider unavailable");
        if (reply->status == 500) throw Failure(503, "PROVIDER_UNAVAILABLE", "Price provider unavailable");
        const auto mime = reply->get_header_value("Content-Type");
        if (mime.substr(0, mime.find(';')) != "application/json")
            throw invalid;
        const auto data = parseProviderBody(reply->body);
        if (reply->status != 200) {
            static const std::map<std::string, int> codes{
                {"UNKNOWN_SYMBOL",404}, {"UNKNOWN_REVISION",404}, {"REVISION_EXPIRED",410},
                {"REQUEST_TOO_LARGE",413}, {"NO_PRIOR_PRICE",422}, {"INSUFFICIENT_HISTORY",422},
                {"INCOMPATIBLE_SERIES",422}, {"RATE_LIMITED",429}, {"DATA_NOT_READY",503},
                {"PROVIDER_UNAVAILABLE",503}};
            if (!data.contains("error") || !data["error"].contains("code") ||
                !data["error"]["code"].is_string()) throw invalid;
            const auto code = data["error"]["code"].get<std::string>();
            if (!codes.count(code) || codes.at(code) != reply->status) throw invalid;
            const auto field = code == "UNKNOWN_SYMBOL" ? "weights" :
                code == "UNKNOWN_REVISION" || code == "REVISION_EXPIRED" ? "revision" :
                code == "DATA_NOT_READY" ? "end" : code == "NO_PRIOR_PRICE" ? "start" : "";
            throw Failure(reply->status, code, "Price window unavailable", field);
        }
        if (!data.contains("source") || data["source"] != source_) throw invalid;
        return data;
    }

private:
    int port_;
    std::string source_, token_;
};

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
        const bool staged = argc >= 4 && std::string(argv[1]) == "--staging";
        const bool dynamic = argc == (staged ? 5 : 2) && std::string(argv[argc - 1]) == "--ephemeral";
        if (!container && argc != 1 + (staged ? 3 : 0) + (dynamic ? 1 : 0)) {
            std::cerr << "Usage: riskforge_api [--container | [--staging PORT synthetic|market] [--ephemeral]]\n";
            return 1;
        }
        std::unique_ptr<riskforge::Provider> provider;
        const std::string source = staged ? argv[3] : "synthetic";
        riskforge::Access access(staged, source == "market");
        if (staged) {
            const std::string number = argv[2];
            int port = 0;
            const auto end = number.data() + number.size();
            const auto parsed = std::from_chars(number.data(), end, port);
            if (parsed.ec != std::errc{} || parsed.ptr != end || port < 1 || port > 65535 ||
                (!dynamic && port == 8080) || (source != "market" && source != "synthetic"))
                throw std::runtime_error("Invalid staging port or source");
            provider = std::make_unique<StagingProvider>(port, source, access.service());
        } else {
            provider = std::make_unique<riskforge::SampleProvider>("data/sample_prices.csv");
        }
        httplib::Server server;
        server.new_task_queue = [] { return new httplib::ThreadPool(2, 2, 8); };
        server.set_payload_max_length(65536);
        server.set_read_timeout(5);
        server.set_write_timeout(5);
        server.set_keep_alive_max_count(10);
        server.Get("/healthz", [source](const httplib::Request&, httplib::Response& res) {
            send(res, {200, riskforge::Json{{"status","ok"},{"source",source}}.dump()});
        });
        std::atomic<unsigned long long> sequence{0};
        std::mutex audit;
        const auto route = [&](const char* path, bool rolling) {
            server.Post(path, [&, rolling](const httplib::Request& req, httplib::Response& res) {
                const auto begin = std::chrono::steady_clock::now();
                const auto decision = access.admit(req.get_header_value_count("Authorization") == 1
                    ? req.get_header_value("Authorization") : "");
                if (decision.status == 429) {
                    res.set_header("Retry-After", "60");
                    send(res, riskforge::error(429, "RATE_LIMITED", "Request limit reached"));
                } else if (decision.status == 401) {
                    res.set_header("WWW-Authenticate", "Bearer");
                    send(res, riskforge::error(401, "UNAUTHENTICATED", "Access token required"));
                } else if (!jsonType(req)) {
                    send(res, riskforge::error(400, "INVALID_REQUEST", "Expected application/json"));
                } else {
                    send(res, riskforge::handle(*provider, req.body, rolling));
                }
                if (access.enabled()) {
                    const auto id = "local-" + std::to_string(++sequence);
                    res.set_header("X-Request-ID", id);
                    const auto elapsed = std::chrono::steady_clock::now() - begin;
                    using namespace std::chrono;
                    const auto event = riskforge::Json{
                        {"request_id", id}, {"slot", decision.slot}, {"status", res.status},
                        {"route", rolling ? "backtests" : "analyses"},
                        {"time", duration_cast<seconds>(system_clock::now().time_since_epoch()).count()},
                        {"duration_ms", duration_cast<milliseconds>(elapsed).count()}};
                    const std::lock_guard<std::mutex> lock(audit);
                    std::cerr << event.dump() << '\n';
                }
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
        std::cout << "RiskForge " << source << " API port " << port << std::endl;
        return server.listen_after_bind() ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "API startup failed: " << e.what() << '\n';
        return 1;
    }
}
