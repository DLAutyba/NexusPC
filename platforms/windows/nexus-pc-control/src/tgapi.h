// Nexus PC Control - Telegram Bot API client over WinHTTP.
//
// SECURITY: the bot token is part of request URLs (Telegram Bot API design).
// It is never logged, never cached to disk by this module, and only ever
// sent to the configured API host (default: api.telegram.org, HTTPS).
#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <optional>
#include "json.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

namespace tg {

struct HttpResult {
    bool transportOk = false;    // got an HTTP response at all
    DWORD winError = 0;
    long status = 0;             // HTTP status code
    std::string body;            // response body (UTF-8)
    bool ApiOk() const {         // Telegram-level {"ok":true}
        return transportOk && status == 200;
    }
};

class Client {
public:
    Client() = default;
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void Configure(const std::wstring& apiBase, std::wstring token, bool allowLocalHttpForTests = false);

    // Open the WinHTTP session. Close() may be called from another thread to
    // abort an in-flight long poll (used for disconnect/exit).
    bool Open();
    void Close(); // closes transport but retains credentials for reconnect
    void ForgetCredentials(); // closes transport and securely clears the in-memory bot token

    // --- Bot API calls -----------------------------------------------------
    HttpResult GetMe();
    HttpResult GetWebhookInfo();
    HttpResult GetUpdates(int64_t offset, int timeoutSec);
    HttpResult SendMessage(const json::Value& payload, DWORD timeoutMs = 40000);
    HttpResult SendChatAction(const json::Value& payload);
    HttpResult SendPhoto(int64_t chatId,
                         const std::wstring& filePath,
                         const std::string& captionUtf8,
                         const std::string& replyMarkupJsonUtf8);
    HttpResult SetMyCommands(const json::Value& payload);
    HttpResult AnswerCallbackQuery(const json::Value& payload);
    HttpResult EditMessageText(const json::Value& payload);
    HttpResult DeleteMessage(int64_t chatId, int64_t messageId);

    bool IsOpen() const;

private:
    HttpResult RawRequest(const char* verb,
                          std::string pathUtf8,
                          const std::string& contentType,
                          std::vector<uint8_t> body, DWORD timeoutMs = 40000);
    HttpResult JsonPost(const std::string& method, const json::Value& payload, DWORD timeoutMs = 40000);

    mutable std::mutex io_;
    HINTERNET session_ = nullptr;
    HINTERNET connect_ = nullptr;
    std::wstring host_;
    std::wstring pathPrefix_;   // "" for api.telegram.org; supports self-hosted bases
    bool secure_ = true;
    bool configValid_ = false;
    INTERNET_PORT port_ = 443;
    std::wstring token_;
};

// Convenience: extract bot username/id from getMe result
struct BotIdentity {
    int64_t id = 0;
    std::string username;      // without @
    std::string firstName;
    bool valid = false;
};
BotIdentity ParseGetMe(const std::string& bodyUtf8);

// URL-encode a UTF-8 string (application/x-www-form-urlencoded)
std::string UrlEncode(const std::string& s);

} // namespace tg
