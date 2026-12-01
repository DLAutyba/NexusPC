// Nexus PC Control - Telegram Bot API client implementation (WinHTTP)
#include "tgapi.h"
#include "log.h"
#include "util.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace tg {

static const char* MOD = "tgapi";

namespace {
struct WipeWideString {
    std::wstring& value;
    ~WipeWideString() {
        if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
    }
};
struct WipeUtf8String {
    std::string& value;
    ~WipeUtf8String() {
        if (!value.empty()) SecureZeroMemory(value.data(), value.size());
    }
};
struct WipeByteVector {
    std::vector<uint8_t>& value;
    ~WipeByteVector() {
        if (!value.empty()) SecureZeroMemory(value.data(), value.size());
    }
};
}

// ---------------------------------------------------------------------------
// URL helpers
// ---------------------------------------------------------------------------

static const char HEXD[] = "0123456789ABCDEF";

std::string UrlEncode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else if (c == ' ') {
            out += "%20";
        } else {
            out += '%';
            out += HEXD[c >> 4];
            out += HEXD[c & 0xF];
        }
    }
    return out;
}

// Parse "https://api.telegram.org" / "http://127.0.0.1:8089/prefix"
static bool ParseApiBase(const std::wstring& base, bool& secure, std::wstring& host,
                         INTERNET_PORT& port, std::wstring& prefix) {
    std::wstring b = util::Trim(base);
    size_t schemePos = b.find(L"://");
    if (schemePos == std::wstring::npos) return false;
    std::wstring scheme = b.substr(0, schemePos);
    std::wstring rest = b.substr(schemePos + 3);
    if (util::IEquals(util::WideToUtf8(scheme), "https")) secure = true;
    else if (util::IEquals(util::WideToUtf8(scheme), "http")) secure = false;
    else return false;

    prefix.clear();
    size_t slash = rest.find(L'/');
    if (slash != std::wstring::npos) {
        prefix = rest.substr(slash);          // includes leading '/'
        rest = rest.substr(0, slash);
    }
    host = rest;
    if (host.empty()) return false;
    size_t colon = host.rfind(L':');
    port = secure ? 443 : 80;
    if (colon != std::wstring::npos && colon + 1 < host.size()) {
        int p = _wtoi(host.c_str() + colon + 1);
        if (p > 0 && p < 65536) {
            port = (INTERNET_PORT)p;
            host = host.substr(0, colon);
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Client
// ---------------------------------------------------------------------------

Client::~Client() { ForgetCredentials(); }

void Client::Configure(const std::wstring& apiBase, std::wstring token, bool allowLocalHttpForTests) {
    WipeWideString wipeIncoming{token};
    std::lock_guard<std::mutex> lk(io_);
    if (!token_.empty()) SecureZeroMemory(token_.data(), token_.size() * sizeof(wchar_t));
    token_.clear();
    const std::wstring requested = apiBase.empty() ? L"https://api.telegram.org" : apiBase;
    bool parsed = ParseApiBase(requested, secure_, host_, port_, pathPrefix_);
    const bool officialTelegram = parsed && secure_ &&
        util::IEquals(util::WideToUtf8(host_), "api.telegram.org") && port_ == 443 && pathPrefix_.empty();
    const bool localTestEndpoint = parsed && allowLocalHttpForTests && !secure_ &&
        (util::IEquals(util::WideToUtf8(host_), "127.0.0.1") ||
         util::IEquals(util::WideToUtf8(host_), "localhost"));
    configValid_ = officialTelegram || localTestEndpoint;
    if (!configValid_) {
        secure_ = true; host_ = L"api.telegram.org"; port_ = 443; pathPrefix_.clear();
        logger::Error(MOD, "API endpoint rejected: production requires https://api.telegram.org; HTTP is allowed only for loopback test mode");
        return;
    }
    token_ = std::move(token);
    logger::Info(MOD, officialTelegram ? "Telegram API endpoint configured over HTTPS"
                                       : "loopback test API endpoint configured (HTTP test mode)");
}

bool Client::Open() {
    std::lock_guard<std::mutex> lk(io_);
    if (!configValid_ || token_.empty()) return false;
    if (session_) return true;
    session_ = WinHttpOpen(L"NexusPCControl/1.7.0",
                           WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                           WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session_) {
        logger::Error(MOD, "WinHttpOpen failed err=" + std::to_string(GetLastError()));
        return false;
    }
    // resolve, connect, send, receive (long poll 25s + margin)
    WinHttpSetTimeouts(session_, 10000, 15000, 30000, 40000);
    connect_ = WinHttpConnect(session_, host_.c_str(), port_, 0);
    if (!connect_) {
        DWORD e = GetLastError();
        WinHttpCloseHandle(session_); session_ = nullptr;
        logger::Error(MOD, "WinHttpConnect failed err=" + std::to_string(e));
        return false;
    }
    logger::Info(MOD, "http session open");
    return true;
}

void Client::Close() {
    std::lock_guard<std::mutex> lk(io_);
    if (connect_) { WinHttpCloseHandle(connect_); connect_ = nullptr; }
    if (session_)  { WinHttpCloseHandle(session_); session_ = nullptr; }
}

void Client::ForgetCredentials() {
    std::lock_guard<std::mutex> lk(io_);
    if (connect_) { WinHttpCloseHandle(connect_); connect_ = nullptr; }
    if (session_)  { WinHttpCloseHandle(session_); session_ = nullptr; }
    if (!token_.empty()) SecureZeroMemory(token_.data(), token_.size() * sizeof(wchar_t));
    token_.clear();
    configValid_ = false;
    host_.clear();
    pathPrefix_.clear();
    secure_ = true;
    port_ = 443;
}

bool Client::IsOpen() const {
    std::lock_guard<std::mutex> lk(io_);
    return session_ != nullptr;
}

HttpResult Client::RawRequest(const char* verb,
                              std::string pathUtf8,
                              const std::string& contentType,
                              std::vector<uint8_t> body, DWORD timeoutMs) {
    WipeUtf8String wipePathUtf8{pathUtf8};
    WipeByteVector wipeBody{body};
    HttpResult res;
    if (body.size() > static_cast<size_t>(MAXDWORD)) {
        res.winError = ERROR_FILE_TOO_LARGE;
        return res;
    }
    HINTERNET session = nullptr, connect = nullptr;
    {
        std::lock_guard<std::mutex> lk(io_);
        session = session_;
        connect = connect_;
    }
    if (!session || !connect) {
        res.winError = ERROR_WINHTTP_NOT_INITIALIZED;
        return res;
    }

    std::wstring path = util::Utf8ToWide(pathUtf8);
    struct WipeWide { std::wstring& value; ~WipeWide() { if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t)); } } wipePath{path};
    HINTERNET request = WinHttpOpenRequest(connect, util::Utf8ToWide(verb).c_str(),
                                           path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           secure_ ? WINHTTP_FLAG_SECURE : 0);
    if (!request) {
        res.winError = GetLastError();
        return res;
    }

    // Bot API tokens are embedded in the request path. Never follow redirects:
    // a redirect could otherwise move a credential-bearing URL to another host.
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY,
                          &redirectPolicy, sizeof(redirectPolicy))) {
        res.winError = GetLastError();
        WinHttpCloseHandle(request);
        return res;
    }

    // Long polling needs a generous receive window. OS shutdown notices pass
    // a shorter timeout so Windows is never held up by a stalled network.
    const DWORD boundedTimeout = std::clamp<DWORD>(timeoutMs, 1000, 40000);
    WinHttpSetTimeouts(request,
        std::min<DWORD>(10000, boundedTimeout),
        std::min<DWORD>(15000, boundedTimeout),
        std::min<DWORD>(30000, boundedTimeout),
        boundedTimeout);

    BOOL sent = FALSE;
    if (body.empty()) {
        sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                  WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    } else {
        std::wstring headers = util::Fmt(L"Content-Type: %hs\r\n", contentType.c_str());
        sent = WinHttpSendRequest(request, headers.c_str(), (DWORD)headers.size(),
                                  (LPVOID)body.data(), (DWORD)body.size(),
                                  (DWORD)body.size(), 0);
    }
    if (!sent) {
        res.winError = GetLastError();
        WinHttpCloseHandle(request);
        return res;
    }
    if (!WinHttpReceiveResponse(request, nullptr)) {
        res.winError = GetLastError();
        WinHttpCloseHandle(request);
        return res;
    }

    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) {
        res.winError = GetLastError();
        WinHttpCloseHandle(request);
        return res;
    }
    res.status = static_cast<long>(status);
    res.transportOk = true;

    // Read the complete response, but never accept a silently truncated body.
    constexpr size_t kMaxResponseBytes = 16u * 1024u * 1024u;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(request, &avail)) {
            res.winError = GetLastError();
            res.transportOk = false;
            res.body.clear();
            break;
        }
        if (avail == 0) break;
        if (static_cast<size_t>(avail) > kMaxResponseBytes - res.body.size()) {
            res.winError = ERROR_INSUFFICIENT_BUFFER;
            res.transportOk = false;
            res.body.clear();
            break;
        }
        std::vector<char> buf(avail);
        DWORD read = 0;
        if (!WinHttpReadData(request, buf.data(), avail, &read)) {
            res.winError = GetLastError();
            res.transportOk = false;
            res.body.clear();
            break;
        }
        if (read == 0) {
            res.winError = ERROR_HANDLE_EOF;
            res.transportOk = false;
            res.body.clear();
            break;
        }
        res.body.append(buf.data(), read);
    }
    WinHttpCloseHandle(request);
    return res;
}

static std::string BotPath(const std::wstring& pathPrefix, std::wstring token,
                           const std::string& method, const std::string& query = "") {
    WipeWideString wipeToken{token};
    // /bot<token>/<method>[?query]. The UTF-8 token copy is also wiped.
    std::string tokenUtf8 = util::WideToUtf8(token);
    WipeUtf8String wipeTokenUtf8{tokenUtf8};
    std::string path = util::WideToUtf8(pathPrefix) + "/bot" + tokenUtf8 + "/" + method;
    if (!query.empty()) path += "?" + query;
    return path;
}

HttpResult Client::GetMe() {
    std::wstring token;
    std::wstring prefix;
    { std::lock_guard<std::mutex> lk(io_); token = token_; prefix = pathPrefix_; }
    WipeWideString wipeToken{token};
    return RawRequest("GET", BotPath(prefix, std::move(token), "getMe"), "", {});
}

HttpResult Client::GetWebhookInfo() {
    std::wstring token, prefix;
    { std::lock_guard<std::mutex> lk(io_); token = token_; prefix = pathPrefix_; }
    WipeWideString wipeToken{token};
    return RawRequest("GET", BotPath(prefix, std::move(token), "getWebhookInfo"), "", {});
}

HttpResult Client::GetUpdates(int64_t offset, int timeoutSec) {
    std::wstring token, prefix;
    { std::lock_guard<std::mutex> lk(io_); token = token_; prefix = pathPrefix_; }
    WipeWideString wipeToken{token};
    std::string q = "offset=" + std::to_string(offset) +
                    "&timeout=" + std::to_string(timeoutSec) +
                    "&allowed_updates=" + UrlEncode("[\"message\",\"callback_query\"]");
    return RawRequest("GET", BotPath(prefix, std::move(token), "getUpdates", q), "", {});
}

HttpResult Client::JsonPost(const std::string& method, const json::Value& payload, DWORD timeoutMs) {
    std::wstring token, prefix;
    { std::lock_guard<std::mutex> lk(io_); token = token_; prefix = pathPrefix_; }
    WipeWideString wipeToken{token};
    std::string body = payload.Dump();
    return RawRequest("POST", BotPath(prefix, std::move(token), method),
                      "application/json",
                      std::vector<uint8_t>(body.begin(), body.end()), timeoutMs);
}

HttpResult Client::SendMessage(const json::Value& payload, DWORD timeoutMs) { return JsonPost("sendMessage", payload, timeoutMs); }
HttpResult Client::SendChatAction(const json::Value& payload)   { return JsonPost("sendChatAction", payload); }
HttpResult Client::SetMyCommands(const json::Value& payload)    { return JsonPost("setMyCommands", payload); }
HttpResult Client::AnswerCallbackQuery(const json::Value& p)    { return JsonPost("answerCallbackQuery", p); }
HttpResult Client::EditMessageText(const json::Value& p)        { return JsonPost("editMessageText", p); }

HttpResult Client::DeleteMessage(int64_t chatId, int64_t messageId) {
    json::Value p = json::Value::MakeObj();
    p.Set("chat_id", json::Value::MakeInt(chatId));
    p.Set("message_id", json::Value::MakeInt(messageId));
    return JsonPost("deleteMessage", p);
}

HttpResult Client::SendPhoto(int64_t chatId, const std::wstring& filePath,
                             const std::string& captionUtf8,
                             const std::string& replyMarkupJsonUtf8) {
    std::wstring token, prefix;
    { std::lock_guard<std::mutex> lk(io_); token = token_; prefix = pathPrefix_; }
    WipeWideString wipeToken{token};

    WIN32_FILE_ATTRIBUTE_DATA fileInfo{};
    if (!GetFileAttributesExW(filePath.c_str(), GetFileExInfoStandard, &fileInfo)) {
        HttpResult res;
        res.winError = GetLastError();
        return res;
    }
    const uint64_t fileSize = (static_cast<uint64_t>(fileInfo.nFileSizeHigh) << 32) |
                              static_cast<uint64_t>(fileInfo.nFileSizeLow);
    if (fileSize == 0 || fileSize > 10'000'000ULL) {
        HttpResult res;
        res.winError = ERROR_FILE_TOO_LARGE;
        return res;
    }
    std::vector<uint8_t> fileBytes;
    WipeByteVector wipeFileBytes{fileBytes};
    if (!util::ReadFileBytes(filePath, fileBytes) || fileBytes.empty()) {
        HttpResult res;
        res.winError = ERROR_READ_FAULT;
        return res;
    }

    // Choose MIME from the complete extension (including .jpeg, not just its last four chars).
    const wchar_t* mime = L"image/png";
    const size_t dot = filePath.find_last_of(L'.');
    if (dot != std::wstring::npos) {
        std::wstring ext = filePath.substr(dot);
        for (auto& c : ext) c = static_cast<wchar_t>(towlower(c));
        if (ext == L".jpg" || ext == L".jpeg") mime = L"image/jpeg";
    }

    static const char* B = "NexusPCBoundary7MA4YWxkTrZu0gW";
    std::string boundary = B;

    std::string head;
    auto addField = [&](const char* name, const std::string& value) {
        head += "--"; head += boundary; head += "\r\n";
        head += "Content-Disposition: form-data; name=\""; head += name; head += "\"\r\n\r\n";
        head += value; head += "\r\n";
    };
    addField("chat_id", std::to_string(chatId));
    if (!captionUtf8.empty()) addField("caption", captionUtf8);
    if (!replyMarkupJsonUtf8.empty()) addField("reply_markup", replyMarkupJsonUtf8);
    head += "--"; head += boundary; head += "\r\n";
    head += "Content-Disposition: form-data; name=\"photo\"; filename=\"screenshot\"\r\n";
    head += "Content-Type: " + util::WideToUtf8(mime) + "\r\n\r\n";

    std::string tail = "\r\n--" + boundary + "--\r\n";

    std::vector<uint8_t> bodyBytes;
    std::string headStr = head;
    bodyBytes.reserve(headStr.size() + fileBytes.size() + tail.size());
    bodyBytes.insert(bodyBytes.end(), headStr.begin(), headStr.end());
    bodyBytes.insert(bodyBytes.end(), fileBytes.begin(), fileBytes.end());
    bodyBytes.insert(bodyBytes.end(), tail.begin(), tail.end());

    std::string ct = "multipart/form-data; boundary=" + boundary;
    return RawRequest("POST", BotPath(prefix, std::move(token), "sendPhoto"), ct, std::move(bodyBytes));
}

// ---------------------------------------------------------------------------
// getMe parsing
// ---------------------------------------------------------------------------

BotIdentity ParseGetMe(const std::string& bodyUtf8) {
    BotIdentity id;
    try {
        json::Value root = json::Value::Parse(bodyUtf8);
        if (!root.GetBool("ok", false)) return id;
        auto* result = root.Find("result");
        if (!result) return id;
        id.id = result->GetInt("id", 0);
        id.username = result->GetString("username", "");
        id.firstName = result->GetString("first_name", "");
        id.valid = id.id != 0;
    } catch (const std::exception&) {
        // leave valid=false
    }
    return id;
}

} // namespace tg
