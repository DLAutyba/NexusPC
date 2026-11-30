// Nexus PC Control - local mock of the Telegram Bot API for end-to-end tests.
//
// Listens on 127.0.0.1:<port> (plain HTTP; the app's apiBase points here).
// - Accepts only token TEST123:mockbot -> bot @nexus_mock_bot (401 otherwise)
// - getUpdates: serves updates queued via testdata/inbox/<n>_<name>.json files
//   (each file = one full Update object); respects Telegram's offset and deletes
//   updates older than the requested offset.
// - sendMessage / editMessageText / answerCallbackQuery / setMyCommands:
//   appended to testdata/outbox.jsonl
// - sendPhoto: multipart body parsed, photo bytes saved to testdata/photo_<n>.png
//
// Usage: mocktg.exe <port> <testDataDir>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <climits>
#include <cerrno>
#include <cstring>

namespace fs = std::filesystem;

static std::string ReadAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void AppendOutbox(const fs::path& dataDir, const std::string& line) {
    fs::create_directories(dataDir);
    std::ofstream f(dataDir / "outbox.jsonl", std::ios::app);
    f << line << "\n";
}

struct Request {
    std::string method;      // GET/POST
    std::string path;        // /bot<token>/<method>
    std::map<std::string, std::string> headers;
    std::string body;
};

static bool RecvLine(SOCKET s, std::string& line) {
    line.clear();
    char c;
    while (true) {
        int n = recv(s, &c, 1, 0);
        if (n <= 0) return false;
        if (c == '\n') break;
        if (c != '\r') line += c;
        if (line.size() > 65536) return false;
    }
    return true;
}

static bool SendAll(SOCKET s, const char* data, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

static void Respond(SOCKET s, int code, const std::string& body) {
    char hdr[256];
    snprintf(hdr, sizeof(hdr),
             "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\n"
             "Content-Length: %zu\r\nConnection: close\r\n\r\n",
             code, code == 200 ? "OK" : (code == 401 ? "Unauthorized" : "Error"), body.size());
    SendAll(s, hdr, (int)strlen(hdr));
    SendAll(s, body.data(), (int)body.size());
}

static long long QueryInt(const std::string& query, const char* key, long long fallback) {
    const std::string prefix = std::string(key) + "=";
    size_t pos = query.find(prefix);
    if (pos == std::string::npos) return fallback;
    pos += prefix.size();
    char* end = nullptr;
    const long long value = std::strtoll(query.c_str() + pos, &end, 10);
    return end == query.c_str() + pos ? fallback : value;
}

static long long UpdateId(const std::string& json) {
    const size_t key = json.find("\"update_id\"");
    if (key == std::string::npos) return -1;
    const size_t colon = json.find(':', key + 11);
    if (colon == std::string::npos) return -1;
    size_t pos = colon + 1;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
    char* end = nullptr;
    const long long value = std::strtoll(json.c_str() + pos, &end, 10);
    return end == json.c_str() + pos ? -1 : value;
}

static void HandleClient(SOCKET s, const fs::path& dataDir, int& msgCounter, int& photoCounter) {
    std::string reqLine;
    if (!RecvLine(s, reqLine)) return;
    Request req;
    size_t sp1 = reqLine.find(' ');
    size_t sp2 = reqLine.rfind(' ');
    if (sp1 == std::string::npos || sp2 == std::string::npos || sp2 <= sp1) return;
    req.method = reqLine.substr(0, sp1);
    req.path = reqLine.substr(sp1 + 1, sp2 - sp1 - 1);

    std::string hline;
    size_t contentLen = 0;
    bool badContentLength = false;
    bool isMultipart = false;
    std::string boundary;
    while (true) {
        if (!RecvLine(s, hline)) return;
        if (hline.empty()) break;
        size_t colon = hline.find(':');
        if (colon != std::string::npos) {
            std::string key = hline.substr(0, colon);
            std::string val = hline.substr(colon + 1);
            for (auto& c : key) c = (char)tolower(c);
            while (!val.empty() && val[0] == ' ') val.erase(0, 1);
            req.headers[key] = val;
            if (key == "content-length") {
                errno = 0;
                char* end = nullptr;
                const unsigned long long parsed = std::strtoull(val.c_str(), &end, 10);
                constexpr unsigned long long kMaxRequestBytes = 16ULL * 1024ULL * 1024ULL;
                if (errno != 0 || end == val.c_str() || *end != '\0' ||
                    (!val.empty() && val[0] == '-') || parsed > kMaxRequestBytes) {
                    badContentLength = true;
                } else {
                    contentLen = static_cast<size_t>(parsed);
                }
            }
            if (key == "content-type" && val.find("multipart/form-data") != std::string::npos) {
                isMultipart = true;
                size_t eq = val.find("boundary=");
                if (eq != std::string::npos) boundary = val.substr(eq + 9);
            }
        }
    }
    if (badContentLength) {
        Respond(s, 413, "{\"ok\":false,\"description\":\"invalid or oversized request body\"}");
        return;
    }
    req.body.resize(contentLen);
    size_t got = 0;
    while (got < contentLen) {
        const size_t remaining = contentLen - got;
        const int requestChunk = static_cast<int>(std::min(remaining, static_cast<size_t>(INT_MAX)));
        int n = recv(s, req.body.data() + got, requestChunk, 0);
        if (n <= 0) break;
        got += static_cast<size_t>(n);
    }
    if (got != contentLen) return; // never process a partial HTTP request body

    // Route: /bot<token>/<method>[?query]
    std::string token, method, query;
    {
        const std::string prefix = "/bot";
        if (req.path.rfind(prefix, 0) != 0) { Respond(s, 404, "{\"ok\":false}"); return; }
        std::string rest = req.path.substr(prefix.size());
        size_t slash = rest.find('/');
        if (slash == std::string::npos) { Respond(s, 404, "{\"ok\":false}"); return; }
        token = rest.substr(0, slash);
        rest = rest.substr(slash + 1);
        size_t qm = rest.find('?');
        if (qm != std::string::npos) { query = rest.substr(qm + 1); rest = rest.substr(0, qm); }
        method = rest;
    }

    if (token != "TEST123:mockbot") {
        Respond(s, 401, "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}");
        return;
    }

    if (method == "getMe") {
        Respond(s, 200, "{\"ok\":true,\"result\":{\"id\":777000,\"is_bot\":true,"
                        "\"first_name\":\"Nexus Mock\",\"username\":\"nexus_mock_bot\","
                        "\"can_join_groups\":true,\"can_read_all_group_messages\":false,"
                        "\"supports_inline_queries\":false}}");
        return;
    }

    if (method == "getWebhookInfo") {
        Respond(s, 200, "{\"ok\":true,\"result\":{\"url\":\"\",\"has_custom_certificate\":false,"
                        "\"pending_update_count\":0}}");
        return;
    }

    if (method == "getUpdates") {
        // Check the one-shot failure before the normal early return path.
        if (fs::exists(dataDir / "fail_next")) {
            fs::remove(dataDir / "fail_next");
            Respond(s, 502, "{\"ok\":false,\"error_code\":502,\"description\":\"Bad Gateway\"}");
            return;
        }
        // Serve queued updates in filename order and honor Telegram's offset.
        // A real Bot API drops every update with update_id < offset; mirror that
        // behavior so the E2E suite catches out-of-order fixture IDs.
        const long long offset = QueryInt(query, "offset", 0);
        std::vector<fs::path> files;
        for (auto& e : fs::directory_iterator(dataDir / "inbox"))
            if (e.path().extension() == ".json") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (const auto& file : files) {
            const std::string candidate = ReadAll(file);
            const long long updateId = UpdateId(candidate);
            if (updateId >= 0 && updateId < offset) {
                fs::remove(file); // stale update acknowledged/discarded by offset
                continue;
            }
            fs::remove(file);
            Respond(s, 200, ("{\"ok\":true,\"result\":[" + candidate + "]}").c_str());
            return;
        }
        Sleep(700); // emulate calm long poll
        Respond(s, 200, "{\"ok\":true,\"result\":[]}");
        return;
    }

    if (method == "sendMessage" || method == "editMessageText") {
        std::string body = req.body;
        // escape newlines for jsonl
        std::string flat;
        for (char c : body) {
            if (c == '\n') flat += "\\n";
            else flat += c;
        }
        AppendOutbox(dataDir, "{\"type\":\"" + method + "\",\"body\":" + flat + "}");
        // extract chat_id for the reply shape (crude but enough for the app)
        size_t cid = body.find("\"chat_id\":");
        std::string chatId = cid != std::string::npos ? body.substr(cid + 10, 12) : "1";
        chatId = chatId.substr(0, chatId.find_first_of(",}"));
        Respond(s, 200, ("{\"ok\":true,\"result\":{\"message_id\":" +
                          std::to_string(++msgCounter) +
                          ",\"chat\":{\"id\":" + chatId + ",\"type\":\"private\"},\"date\":1700000000,\"text\":\"ok\"}}").c_str());
        return;
    }

    if (method == "sendPhoto") {
        photoCounter++;
        std::string photoPath = (dataDir / ("photo_" + std::to_string(photoCounter) + ".bin")).string();
        std::string caption;
        std::string chatId = "1";
        if (isMultipart && !boundary.empty()) {
            std::string delim = "--" + boundary;
            // split parts
            size_t pos = 0;
            std::vector<std::pair<std::string, std::string>> fields; // name, value-or-file
            while (true) {
                size_t p1 = req.body.find(delim, pos);
                if (p1 == std::string::npos) break;
                size_t p2 = req.body.find(delim, p1 + delim.size());
                if (p2 == std::string::npos) p2 = req.body.size();
                std::string part = req.body.substr(p1 + delim.size() + 2 /*CRLF*/, p2 - p1 - delim.size() - 4);
                size_t hdrEnd = part.find("\r\n\r\n");
                if (hdrEnd == std::string::npos) break;
                std::string partHeaders = part.substr(0, hdrEnd);
                std::string partBody = part.substr(hdrEnd + 4);
                // name extraction
                size_t namePos = partHeaders.find("name=\"");
                std::string name = namePos != std::string::npos
                    ? partHeaders.substr(namePos + 6, partHeaders.find('"', namePos + 6) - namePos - 6) : "";
                bool isFile = partHeaders.find("filename=") != std::string::npos;
                if (isFile) {
                    std::ofstream f(photoPath, std::ios::binary);
                    f.write(partBody.data(), (std::streamsize)partBody.size());
                    fields.push_back({name, "<file:" + std::to_string(partBody.size()) + " bytes>"});
                } else {
                    fields.push_back({name, partBody});
                }
                pos = p2;
            }
            for (auto& kv : fields) {
                if (kv.first == "chat_id") chatId = kv.second;
                if (kv.first == "caption") caption = kv.second;
            }
        } else {
            photoPath = "";
        }
        std::string flat = caption;
        std::string flat2;
        for (char c : flat) { if (c == '\n') flat2 += "\\n"; else flat2 += c; }
        AppendOutbox(dataDir, "{\"type\":\"sendPhoto\",\"chat_id\":" + chatId +
                     ",\"file\":\"" + photoPath + "\",\"caption\":\"" + flat2 + "\"}");
        Respond(s, 200, ("{\"ok\":true,\"result\":{\"message_id\":" +
                          std::to_string(++msgCounter) +
                          ",\"chat\":{\"id\":" + chatId + ",\"type\":\"private\"},\"photo\":[]}}").c_str());
        return;
    }

    if (method == "setMyCommands" || method == "answerCallbackQuery" || method == "deleteMessage") {
        std::string flat;
        for (char c : req.body) { if (c == '\n') flat += "\\n"; else flat += c; }
        AppendOutbox(dataDir, "{\"type\":\"" + method + "\",\"body\":" + flat + "}");
        Respond(s, 200, "{\"ok\":true,\"result\":true}");
        return;
    }

    Respond(s, 200, "{\"ok\":true,\"result\":{}}");
}

int main(int argc, char** argv) {
    int port = argc > 1 ? atoi(argv[1]) : 8090;
    fs::path dataDir = argc > 2 ? fs::path(argv[2]) : fs::path(".");

    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return 1;
    BOOL reuse = TRUE;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, (sockaddr*)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "bind failed %d\n", WSAGetLastError());
        return 1;
    }
    if (listen(listener, 16) != 0) return 1;

    printf("mock telegram listening on 127.0.0.1:%d, data dir: %s\n",
           port, dataDir.string().c_str());
    fflush(stdout);

    fs::create_directories(dataDir / "inbox");

    int msgCounter = 100;
    int photoCounter = 0;
    bool running = true;
    while (running) {
        SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) continue;
        DWORD timeout = 15000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
        HandleClient(client, dataDir, msgCounter, photoCounter);
        closesocket(client);
    }
    WSACleanup();
    return 0;
}
