#pragma once
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

namespace riskforge {

// Process-local staging identities. A new process starts with a new key set.
class Access {
    using Clock = std::chrono::steady_clock;
    struct Slot {
        std::string bearer;
        std::deque<Clock::time_point> requests;
    };
    std::vector<Slot> slots_;
    std::mutex mutex_;
    std::string service_;

    static bool valid(const std::string& s) {
        return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos;
    }

    static bool matches(const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        volatile unsigned diff = 0;
        for (std::size_t i = 0; i < a.size(); ++i)
            diff |= static_cast<unsigned char>(a[i] ^ b[i]);
        return diff == 0;
    }

public:
    struct Decision {
        int status;
        std::size_t slot;
    };

    Access(bool staged, bool market) {
        const auto* users = std::getenv("RISKFORGE_USER_TOKENS");
        const auto* service = std::getenv("RISKFORGE_PROVIDER_TOKEN");
        if (service) service_ = service;
        if (market && (!users || !service))
            throw std::runtime_error("Market mode requires user and provider credentials");
        if (service && !valid(service_))
            throw std::runtime_error("Invalid provider credential");
        if (staged && (users != nullptr) != (service != nullptr))
            throw std::runtime_error("Configure both credential types for protected staging");
        slots_.push_back({"", {}});  // Anonymous preview or failed authentication.
        if (!users) return;
        std::string list(users);
        std::size_t start = 0;
        for (;;) {
            const auto end = list.find(',', start);
            const auto token = list.substr(start, end - start);
            if (!valid(token) || token == service_ || slots_.size() > 32)
                throw std::runtime_error("Invalid user credential configuration");
            const auto bearer = "Bearer " + token;
            for (const auto& slot : slots_)
                if (slot.bearer == bearer) throw std::runtime_error("Duplicate user credential");
            slots_.push_back({bearer, {}});
            if (end == std::string::npos) break;
            start = end + 1;
        }
    }

    bool enabled() const { return slots_.size() > 1; }
    const std::string& service() const { return service_; }

    Decision admit(const std::string& auth) {
        if (!enabled()) return {200, 0};
        std::size_t found = 0;
        for (std::size_t i = 1; i < slots_.size(); ++i)
            if (matches(auth, slots_[i].bearer)) found = i;
        const std::lock_guard<std::mutex> lock(mutex_);
        auto& window = slots_[found].requests;
        const auto now = Clock::now();
        while (!window.empty() && now - window.front() >= std::chrono::minutes(1))
            window.pop_front();
        if (window.size() >= 30) return {429, found};
        window.push_back(now);
        return {found ? 200 : 401, found};
    }
};
}  // namespace riskforge
