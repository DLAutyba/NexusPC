#pragma once

#include "config.h"
#include "json.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace nexus {

class TelegramAgent {
public:
    TelegramAgent(ConfigStore& store, std::atomic<bool>& stopFlag);
    void Run();

private:
    struct HttpResponse {
        bool transportOk = false;
        long status = 0;
        std::string body;
    };
    struct PendingAction {
        std::string nonce;
        std::int64_t chatId = 0;
        bool reboot = false;
        std::chrono::steady_clock::time_point expires;
    };
    struct ScheduledAction {
        std::int64_t chatId = 0;
        bool reboot = false;
        std::chrono::steady_clock::time_point executeAt;
    };

    HttpResponse Request(const std::string& method,
                         const std::string& query = {},
                         const std::string& jsonBody = {},
                         long timeoutSeconds = 12,
                         bool allowDuringShutdown = false);
    bool ApiOk(const HttpResponse& response, const char* method, json::Value* parsed = nullptr);
    bool SendText(std::int64_t chatId, const std::string& text,
                  const json::Value* replyMarkup = nullptr, bool allowDuringShutdown = false);
    bool SendPhoto(std::int64_t chatId, const std::string& path, const std::string& caption);
    void AnswerCallback(const std::string& callbackId, const std::string& text = {});
    void HandleUpdate(const json::Value& update);
    void HandleMessage(const json::Value& message);
    void HandleCallback(const json::Value& callback);
    void HandleCommand(std::int64_t chatId, std::int64_t userId,
                       const std::string& command, const std::string& rawText);
    void Deny(std::int64_t chatId);
    void CheckScheduledAction();
    void CheckResourceAlerts();
    bool SaveConfigChange(bool lifecycle, bool enabled, std::string& error);
    void Log(const std::string& message) const;

    Config config_;
    ConfigStore& store_;
    std::atomic<bool>& stopFlag_;
    std::string botUsername_;
    std::int64_t updateOffset_ = 0;
    std::map<std::int64_t, std::chrono::steady_clock::time_point> deniedAt_;
    PendingAction pending_;
    ScheduledAction scheduled_;
    bool startupNotified_ = false;
    std::optional<std::chrono::steady_clock::time_point> cpuHighSince_;
    std::optional<std::chrono::steady_clock::time_point> ramHighSince_;
    bool cpuAlertActive_ = false;
    bool ramAlertActive_ = false;
    std::chrono::steady_clock::time_point lastAlertCheck_{};
};

} // namespace nexus
