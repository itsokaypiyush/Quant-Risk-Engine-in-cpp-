#include "Service.hpp"
#include "Prices.hpp"
#include "qre/Backtest.hpp"
#include "qre/RiskEngine.hpp"
#include "qre/ReturnCalculator.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <regex>
#include <set>
#include <vector>

namespace riskforge {
namespace {
using namespace std;

void require(bool ok, const string& field) {
    if (!ok) throw Failure(400, "INVALID_REQUEST", "Invalid or missing field", field);
}

void budget(bool ok) {
    if (!ok) throw Failure(413, "REQUEST_TOO_LARGE", "Local workload limit exceeded");
}

Json parse(const string& body, size_t limit = 65536) {
    budget(body.size() <= limit);
    vector<set<string>> keys;
    try {
        return Json::parse(body, [&](int depth, Json::parse_event_t event, Json& value) {
            budget(depth <= 12);
            using Event = Json::parse_event_t;
            if (event == Event::object_start) keys.emplace_back();
            if (event == Event::object_end) keys.pop_back();
            if (event == Event::key && !keys.back().insert(value.get<string>()).second)
                throw Failure(400, "INVALID_JSON", "Duplicate object key");
            return true;
        });
    } catch (const Json::exception&) {
        throw Failure(400, "INVALID_JSON", "Malformed JSON or non-finite number");
    }
}

void fields(const Json& obj, const set<string>& allowed, const string& field) {
    require(obj.is_object(), field);
    for (auto it = obj.begin(); it != obj.end(); ++it) require(allowed.count(it.key()), field);
}

string text(const Json& obj, const string& key) {
    require(obj.contains(key) && obj.at(key).is_string() &&
            !obj.at(key).get_ref<const string&>().empty(), key);
    return obj.at(key).get<string>();
}

double number(const Json& n, const string& key) {
    require(n.is_number() && isfinite(n.get<double>()), key);
    return n.get<double>();
}

double option(const Json& obj, const string& key, double fallback) {
    return obj.contains(key) ? number(obj.at(key), key) : fallback;
}

uint64_t integer(const Json& obj, const string& key, uint64_t fallback,
                 uint64_t minimum, uint64_t maximum) {
    if (!obj.contains(key)) return fallback;
    const auto& n = obj.at(key);
    require(n.is_number_unsigned() && n.get<uint64_t>() >= minimum, key);
    const auto value = n.get<uint64_t>();
    if (key == "seed") require(value <= maximum, key);
    else budget(value <= maximum);
    return value;
}

const set<string> riskNames{
    "volatility", "historical_var", "historical_cvar", "parametric_var", "parametric_cvar",
    "evt_var", "evt_cvar", "monte_carlo_var", "monte_carlo_cvar", "max_drawdown",
    "ewma_volatility", "garch_volatility", "high_vol_probability"};
const set<string> otherNames{"weight", "gross_exposure", "net_exposure", "risk_contribution",
                             "sharpe", "sortino", "low_vol_probability"};

struct Analysis {
    qre::RiskConfig config;
    set<string> metrics;
    map<string, double> limits;
};

Analysis analysisOptions(const Json& request, size_t assets) {
    Analysis options;
    if (request.contains("metrics")) {
        const auto& selection = request.at("metrics");
        require(selection.is_array() && !selection.empty(), "metrics");
        for (const auto& item : selection) {
            require(item.is_string(), "metrics");
            const auto name = item.get<string>();
            require((riskNames.count(name) || otherNames.count(name)) &&
                    options.metrics.insert(name).second, "metrics");
        }
    }
    if (request.contains("limits")) {
        const auto& limits = request.at("limits");
        require(limits.is_object(), "limits");
        for (auto it = limits.begin(); it != limits.end(); ++it) {
            const auto& name = it.key();
            const auto value = number(it.value(), "limits");
            require(riskNames.count(name) && value >= 0 &&
                    (options.metrics.empty() || options.metrics.count(name)), "limits");
            if (name == "high_vol_probability" || name == "max_drawdown")
                require(value <= 1, "limits");
            options.limits[name] = value;
        }
    }
    const auto obj = request.value("config", Json::object());
    fields(obj, {"lambda", "periods_per_year", "risk_free_rate", "paths", "horizon",
                 "seed", "compound", "evt_threshold"}, "config");
    auto& c = options.config;
    c.lambda = option(obj, "lambda", c.lambda);
    require(c.lambda > 0 && c.lambda < 1, "lambda");
    c.periodsPerYear = integer(obj, "periods_per_year", c.periodsPerYear, 1, 1000000);
    c.paths = integer(obj, "paths", c.paths, 1, 100000);
    c.horizon = integer(obj, "horizon", c.horizon, 1, 252);
    budget(c.paths * c.horizon * assets * assets <= 5000000);
    c.seed = integer(obj, "seed", c.seed, 0, 9007199254740991ULL);
    c.riskFreeRate = option(obj, "risk_free_rate", 0);
    if (obj.contains("compound")) {
        require(obj.at("compound").is_boolean(), "compound");
        c.compound = obj.at("compound").get<bool>();
    }
    if (obj.contains("evt_threshold")) c.evtThreshold = number(obj.at("evt_threshold"), "evt_threshold");
    return options;
}

qre::BacktestConfig rollingOptions(const Json& request) {
    using Model = qre::VaRModel;
    static const map<string, Model> models{
        {"historical", Model::Historical}, {"parametric", Model::Parametric},
        {"ewma", Model::Ewma}, {"arch", Model::Arch}, {"garch", Model::Garch}, {"hmm", Model::Hmm}};
    qre::BacktestConfig c;
    const auto model = request.contains("model") ? text(request, "model") : "historical";
    require(models.count(model), "model");
    c.model = models.at(model);
    c.window = integer(request, "window", c.window, 2, 1000);
    require(!request.contains("lambda") || c.model == Model::Ewma, "lambda");
    c.lambda = option(request, "lambda", c.lambda);
    require(c.lambda > 0 && c.lambda < 1, "lambda");
    require(request.contains("arch") == (c.model == Model::Arch), "arch");
    if (c.model == Model::Arch) {
        const auto& arch = request.at("arch");
        fields(arch, {"omega", "alpha"}, "arch");
        const double omega = option(arch, "omega", 0);
        const double alpha = option(arch, "alpha", -1);
        require(omega > 0 && alpha >= 0 && alpha < 1, "arch");
        c.arch = qre::ArchParameters{omega, alpha};
    }
    return c;
}

Json analyze(const Window& w, const qre::Portfolio& portfolio, const Analysis& options) {
    const auto result = qre::RiskEngine::run(w.data, portfolio, options.config);
    Json metrics = Json::array(), returns = Json::array(), alerts = Json::array();
    for (size_t i = 0; i < result.portfolioReturns.size(); ++i) {
        if (!isfinite(result.portfolioReturns[i])) throw domain_error("return overflow");
        returns.push_back({{"date", w.data.dates()[i+1].toString()}, {"value", result.portfolioReturns[i]}});
    }
    for (const auto& m : result.metrics) {
        if (!options.metrics.empty() && !options.metrics.count(m.name)) continue;
        metrics.push_back({{"name", m.name}, {"scope", m.scope}, {"note", m.note},
                           {"status", m.value ? "ok" : "unavailable"},
                           {"value", m.value ? Json(*m.value) : Json(nullptr)}});
    }
    for (const auto& a : qre::RiskReport::evaluateAlerts(result, options.limits)) {
        alerts.push_back({{"metric", a.metric}, {"value", a.value}, {"limit", a.limit},
                          {"date", a.date.toString()}});
    }
    return {{"returns", returns}, {"metrics", metrics}, {"alerts", alerts}};
}

Json backtest(const Window& w, const qre::Portfolio& portfolio, const qre::BacktestConfig& c) {
    const size_t count = w.data.size() - 1;
    if (count <= c.window)
        throw Failure(422, "INSUFFICIENT_HISTORY", "Need a return after training", "window");
    if (c.model == qre::VaRModel::Garch || c.model == qre::VaRModel::Hmm)
        budget((count - c.window) * c.window <= 5000);

    // Derive just the aligned returns. Never fit a full-window model here.
    vector<double> returns(count);
    for (size_t i = 0; i < portfolio.size(); ++i) {
        const auto values = qre::ReturnCalculator::compute(
            w.data.prices(portfolio.symbols()[i]), qre::ReturnType::Simple);
        for (size_t t = 0; t < count; ++t) returns[t] += portfolio.weights()[i] * values[t];
    }
    const auto result = qre::Backtest::run(returns, c);
    Json forecasts = Json::array();
    for (const auto& f : result.forecasts) {
        forecasts.push_back({{"date", w.data.dates()[f.index + 1].toString()},
                             {"value_at_risk", f.valueAtRisk}, {"actual_return", f.actualReturn},
                             {"exceeded", f.exceeded}});
    }
    return {{"forecasts", forecasts}, {"exceedances", result.exceedances},
            {"kupiec", {{"likelihood_ratio", result.coverage.likelihoodRatio},
                        {"reject_at_five_percent", result.coverage.rejectAtFivePercent}}}};
}

Json execute(const Provider& provider, const Json& req, bool rolling) {
    set<string> allowed{"start", "end", "revision", "weights", "confidence"};
    if (rolling) allowed.insert({"model", "window", "lambda", "arch"});
    else allowed.insert({"metrics", "limits", "config"});
    fields(req, allowed, "body");
    Query q{text(req, "start"), text(req, "end"), "", {}};
    for (const auto* field : {"start", "end"}) {
        try { qre::Date::parse(text(req, field)); }
        catch (const invalid_argument&) { require(false, field); }
    }
    require(q.start <= q.end, "end");
    if (req.contains("revision")) q.revision = text(req, "revision");
    const auto confidence = option(req, "confidence", 0.95);
    require(confidence > 0 && confidence < 1 && 1 - confidence < 1, "confidence");
    require(req.contains("weights") && req.at("weights").is_object() &&
            !req.at("weights").empty(), "weights");
    const auto& mapping = req.at("weights");
    budget(mapping.size() <= 20);
    vector<double> weights;
    static const regex symbol("[A-Za-z0-9][A-Za-z0-9._:-]*");
    for (auto it = mapping.begin(); it != mapping.end(); ++it) {
        budget(it.key().size() <= 128);
        require(it.key() != "PORTFOLIO" && regex_match(it.key(), symbol), "weights");
        q.symbols.push_back(it.key());
        weights.push_back(number(it.value(), "weights"));
    }
    const auto portfolio = [&]() {
        try { return qre::Portfolio(q.symbols, weights); }
        catch (const invalid_argument&) {
            throw Failure(422, "INVALID_WEIGHTS", "Weights must sum to one", "weights");
        }
    }();
    Analysis options;
    qre::BacktestConfig replay;
    if (rolling) replay = rollingOptions(req);
    else options = analysisOptions(req, weights.size());
    replay.confidence = options.config.confidence = confidence;
    const auto window = align(q, provider.fetch(q));
    auto result = rolling ? backtest(window, portfolio, replay) : analyze(window, portfolio, options);
    result["revision"] = window.revision;
    result["source"] = window.source;
    result["observations"] = window.data.size() - 1;
    result["as_of_date"] = window.data.dates().back().toString();
    result["dropped_dates"] = window.dropped;
    return result;
}
}  // namespace

Json parseProviderBody(const std::string& body) {
    try {
        return parse(body, 4 * 1024 * 1024);
    } catch (const Failure&) {
        throw Failure(502, "INVALID_PROVIDER_RESPONSE", "Invalid price response");
    }
}

Response error(int status, const std::string& code, const std::string& message,
               const std::string& field) {
    static std::atomic<unsigned long long> serial{0};
    Json detail{{"code", code}, {"message", message}, {"field", field.empty() ? Json(nullptr) : Json(field)},
                {"request_id", "rf-" + std::to_string(++serial)},
                {"retryable", status == 429 || status == 503 || status == 504}};
    return {status, Json{{"error", detail}}.dump()};
}

Response handle(const Provider& provider, const std::string& body, bool rolling) {
    try {
        return {200, execute(provider, parse(body), rolling).dump()};
    } catch (const Failure& e) {
        return error(e.status, e.code, e.what(), e.field);
    } catch (const std::domain_error&) {
        return error(422, "MODEL_UNAVAILABLE", "Model cannot run on the selected data");
    } catch (const std::overflow_error&) {
        return error(422, "MODEL_UNAVAILABLE", "Numeric range exceeded");
    } catch (const std::invalid_argument&) {
        return error(422, "MODEL_UNAVAILABLE", "Model input rejected");
    } catch (const std::exception&) {
        return error(500, "INTERNAL_ERROR", "Analysis failed");
    }
}
}  // namespace riskforge
