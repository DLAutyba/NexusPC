#include "telegram.h"
#include "system_info.h"
#include "json.h"

#include <curl/curl.h>
#include <algorithm>
#include <array>
#include <ctime>
#include <utility>
#include <cerrno>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>
#include <thread>
#include <vector>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/random.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>

namespace nexus {
namespace {

struct CurlBuffer { std::string data; std::size_t limit = 8U * 1024U * 1024U; };

int CurlProgress(void* userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* stop = static_cast<const std::atomic<bool>*>(userdata);
    return stop && stop->load() ? 1 : 0;
}

size_t CurlWrite(char* ptr, size_t size, size_t count, void* userdata) {
    auto* out = static_cast<CurlBuffer*>(userdata);
    if (size != 0 && count > static_cast<std::size_t>(-1) / size) return 0;
    const std::size_t n = size * count;
    if (!out || n > out->limit - std::min(out->limit, out->data.size())) return 0;
    out->data.append(ptr, n);
    return n;
}

std::string CommandName(const std::string& text) {
    std::istringstream input(text);
    std::string command;
    input >> command;
    const auto at = command.find('@');
    if (at != std::string::npos) command.resize(at);
    std::transform(command.begin(), command.end(), command.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return command;
}

std::string RandomHex(std::size_t bytes) {
    std::vector<unsigned char> data(bytes);
    std::size_t offset = 0;
    while (offset < data.size()) {
        const ssize_t n = ::getrandom(data.data() + offset, data.size() - offset, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return {};
        offset += static_cast<std::size_t>(n);
    }
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes * 2);
    for (unsigned char v : data) {
        out.push_back(hex[v >> 4]);
        out.push_back(hex[v & 15]);
    }
    return out;
}

std::string ResolveSystemExecutable(std::string_view name) {
    // Never search PATH inherited from a desktop session or user shell.
    static constexpr std::array<std::string_view, 4> trustedDirs{
        "/usr/bin", "/bin", "/usr/sbin", "/sbin"
    };
    if (name.empty() || name.find('/') != std::string_view::npos) return {};
    for (const auto dir : trustedDirs) {
        const std::string candidate = std::string(dir) + "/" + std::string(name);
        struct stat st{};
        if (::stat(candidate.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::access(candidate.c_str(), X_OK) == 0)
            return candidate;
    }
    return {};
}

bool RunCommand(const std::vector<std::string>& args, int timeoutSeconds = 10) {
    if (args.empty() || timeoutSeconds < 1) return false;
    const std::string executable = ResolveSystemExecutable(args[0]);
    if (executable.empty()) return false;
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    argv.push_back(const_cast<char*>(executable.c_str()));
    for (std::size_t i = 1; i < args.size(); ++i) argv.push_back(const_cast<char*>(args[i].c_str()));
    argv.push_back(nullptr);

    const pid_t pid = ::fork();
    if (pid < 0) return false;
    if (pid == 0) {
        const int nullfd = ::open("/dev/null", O_WRONLY | O_CLOEXEC);
        if (nullfd >= 0) {
            (void)::dup2(nullfd, STDOUT_FILENO);
            (void)::dup2(nullfd, STDERR_FILENO);
            ::close(nullfd);
        }
        ::execv(executable.c_str(), argv.data());
        _exit(127);
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSeconds);
    int status = 0;
    for (;;) {
        const pid_t waited = ::waitpid(pid, &status, WNOHANG);
        if (waited == pid) return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (waited < 0 && errno != EINTR) return false;
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }

    (void)::kill(pid, SIGTERM);
    const auto graceDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    for (;;) {
        const pid_t waited = ::waitpid(pid, &status, WNOHANG);
        if (waited == pid) return false;
        if (waited < 0 && errno != EINTR) return false;
        if (std::chrono::steady_clock::now() >= graceDeadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    (void)::kill(pid, SIGKILL);
    while (::waitpid(pid, &status, 0) < 0) { if (errno != EINTR) break; }
    return false;
}

std::string MakeTempPng() {
    std::string pattern = "/tmp/nexuspc-screen-XXXXXX";
    const mode_t oldMask = ::umask(0077);
    char* directory = ::mkdtemp(pattern.data());
    ::umask(oldMask);
    if (!directory) return {};
    return std::string(directory) + "/screen.png";
}

bool CaptureScreen(const std::string& path) {
    const mode_t oldMask = ::umask(0077);
    const bool captured = RunCommand({"grim", path}, 8) ||
                          RunCommand({"gnome-screenshot", "-f", path}, 8) ||
                          RunCommand({"scrot", path}, 8);
    ::umask(oldMask);
    struct stat st{};
    return captured && ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= 9 * 1024 * 1024;
}

json::Value MakeKeyboard(const std::string& confirmData, const std::string& cancelData,
                         const std::string& confirmText) {
    json::Value markup = json::Value::MakeObj();
    json::Value rows = json::Value::MakeArr();
    json::Value row = json::Value::MakeArr();
    json::Value confirm = json::Value::MakeObj();
    confirm.Set("text", json::Value::MakeStr(confirmText));
    confirm.Set("callback_data", json::Value::MakeStr(confirmData));
    row.Push(std::move(confirm));
    rows.Push(std::move(row));
    json::Value cancelRow = json::Value::MakeArr();
    json::Value cancel = json::Value::MakeObj();
    cancel.Set("text", json::Value::MakeStr("Отмена"));
    cancel.Set("callback_data", json::Value::MakeStr(cancelData));
    cancelRow.Push(std::move(cancel));
    rows.Push(std::move(cancelRow));
    markup.Set("inline_keyboard", std::move(rows));
    return markup;
}

json::Value MakeToggleKeyboard(const std::string& enabledData, const std::string& disabledData,
                              const std::string& enabledText, const std::string& disabledText) {
    json::Value markup = json::Value::MakeObj();
    json::Value rows = json::Value::MakeArr();
    json::Value row = json::Value::MakeArr();
    json::Value enabled = json::Value::MakeObj();
    enabled.Set("text", json::Value::MakeStr(enabledText));
    enabled.Set("callback_data", json::Value::MakeStr(enabledData));
    row.Push(std::move(enabled));
    json::Value disabled = json::Value::MakeObj();
    disabled.Set("text", json::Value::MakeStr(disabledText));
    disabled.Set("callback_data", json::Value::MakeStr(disabledData));
    row.Push(std::move(disabled));
    rows.Push(std::move(row));
    json::Value backRow = json::Value::MakeArr();
    json::Value back = json::Value::MakeObj();
    back.Set("text", json::Value::MakeStr("⬅️ Назад к меню"));
    back.Set("callback_data", json::Value::MakeStr("nav:notifications"));
    backRow.Push(std::move(back));
    rows.Push(std::move(backRow));
    markup.Set("inline_keyboard", std::move(rows));
    return markup;
}

json::Value MakeMenuKeyboard(const std::string& page) {
    auto button = [](const char* text, const char* data) {
        json::Value value = json::Value::MakeObj();
        value.Set("text", json::Value::MakeStr(text));
        value.Set("callback_data", json::Value::MakeStr(data));
        return value;
    };
    auto row = [](std::initializer_list<json::Value> items) {
        json::Value value = json::Value::MakeArr();
        for (auto item : items) value.Push(std::move(item));
        return value;
    };
    json::Value markup = json::Value::MakeObj();
    json::Value rows = json::Value::MakeArr();
    if (page == "home") {
        rows.Push(row({button("📊 Статус", "menu:status")}));
        rows.Push(row({button("🧰 Диагностика", "nav:diagnostics"), button("🎛 Управление", "nav:management")}));
        rows.Push(row({button("🔔 Уведомления", "nav:notifications"), button("❓ Помощь", "nav:help")}));
    } else if (page == "diagnostics") {
        rows.Push(row({button("📈 Ресурсы", "menu:resources"), button("🧠 Процессы", "menu:processes")}));
        rows.Push(row({button("🖥 Устройство", "menu:device"), button("💽 Диски", "menu:disks")}));
        rows.Push(row({button("🌐 Сеть", "menu:network"), button("📸 Скриншот", "menu:screenshot")}));
        rows.Push(row({button("⬅️ Назад", "nav:home")}));
    } else if (page == "management") {
        rows.Push(row({button("🔒 Блокировка", "menu:lock")}));
        rows.Push(row({button("🛑 Выключение", "menu:shutdown"), button("🔄 Перезагрузка", "menu:restart")}));
        rows.Push(row({button("↩ Отмена действия", "menu:cancel")}));
        rows.Push(row({button("⬅️ Назад", "nav:home")}));
    } else if (page == "notifications") {
        rows.Push(row({button("📈 CPU/RAM", "menu:alerts")}));
        rows.Push(row({button("🖥 Запуск/выключение", "menu:notifications")}));
        rows.Push(row({button("⬅️ Назад", "nav:home")}));
    } else {
        rows.Push(row({button("⬅️ Назад", "nav:home")}));
    }
    markup.Set("inline_keyboard", std::move(rows));
    return markup;
}

std::string MenuPageText(const std::string& page) {
    if (page == "home") return "NexusPC Linux подключён.\nВыберите раздел.";
    if (page == "diagnostics") return "🧰 Диагностика\nСостояние, ресурсы и сведения об устройстве.";
    if (page == "management") return "🎛 Управление компьютером\nВыключение и перезагрузка требуют отдельного подтверждения.";
    if (page == "notifications") return "🔔 Уведомления\nНастройка тревог и сообщений о запуске/завершении работы.";
    if (page == "help") return "❓ Помощь\n/status, /resources — состояние и ресурсы\n/device, /disks — устройство и диски\n/processes, /network — диагностика\n/screenshot — снимок экрана\n/alerts, /notifications — уведомления\n/lock — блокировка\n/shutdown, /restart — действия с подтверждением\n/cancel — отмена\nКоманды доступны только привязанному аккаунту.";
    return {};
}

bool SystemShutdownIsScheduled() {
    // systemd creates this marker during an orderly poweroff/reboot sequence.
    // A normal GUI stop, Ctrl+C, or service restart does not create it.
    struct stat st{};
    return ::stat("/run/systemd/shutdown/scheduled", &st) == 0 && S_ISREG(st.st_mode);
}

} // namespace

TelegramAgent::TelegramAgent(ConfigStore& store, std::atomic<bool>& stopFlag)
    : config_(store.Get()), store_(store), stopFlag_(stopFlag) {}

void TelegramAgent::Log(const std::string& message) const {
    std::cerr << "[Telegram] " << message << '\n';
}

TelegramAgent::HttpResponse TelegramAgent::Request(const std::string& method,
                                                     const std::string& query,
                                                     const std::string& jsonBody,
                                                     long timeoutSeconds,
                                                     bool allowDuringShutdown) {
    HttpResponse result;
    CURL* curl = ::curl_easy_init();
    if (!curl) return result;
    const std::string url = "https://api.telegram.org/bot" + config_.token + "/" + method + query;
    CurlBuffer buffer;
    struct curl_slist* headers = nullptr;
    if (!jsonBody.empty()) headers = ::curl_slist_append(headers, "Content-Type: application/json; charset=utf-8");
    ::curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    // Bot API tokens are embedded in Telegram API paths; ignore ambient proxy env vars
    // so an untrusted HTTPS_PROXY cannot silently become a credential interception point.
    ::curl_easy_setopt(curl, CURLOPT_PROXY, "");
    ::curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite);
    ::curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
    ::curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    ::curl_easy_setopt(curl, CURLOPT_NOPROGRESS, allowDuringShutdown ? 1L : 0L);
    if (!allowDuringShutdown) {
        ::curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CurlProgress);
        ::curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stopFlag_);
    }
    ::curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    ::curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
    ::curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    ::curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
#if LIBCURL_VERSION_NUM >= 0x075500
    ::curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
#else
    ::curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTPS);
#endif
    ::curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    ::curl_easy_setopt(curl, CURLOPT_USERAGENT, "NexusPC-Linux/" NEXUS_VERSION);
    if (headers) ::curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (!jsonBody.empty()) {
        ::curl_easy_setopt(curl, CURLOPT_POST, 1L);
        ::curl_easy_setopt(curl, CURLOPT_POSTFIELDS, jsonBody.data());
        ::curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(jsonBody.size()));
    }
    const CURLcode code = ::curl_easy_perform(curl);
    if (code == CURLE_OK) {
        result.transportOk = true;
        (void)::curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &result.status);
        result.body = std::move(buffer.data);
    }
    if (headers) ::curl_slist_free_all(headers);
    ::curl_easy_cleanup(curl);
    return result;
}

bool TelegramAgent::ApiOk(const HttpResponse& response, const char* method, json::Value* parsed) {
    if (!response.transportOk) {
        Log(std::string(method) + " transport failed (network/TLS/timeout); token and request URL were not logged");
        return false;
    }
    if (response.status != 200) {
        Log(std::string(method) + " returned HTTP " + std::to_string(response.status) +
            "; token and request URL were not logged");
        return false;
    }
    try {
        json::Value root = json::Value::Parse(response.body);
        if (!root.GetBool("ok", false)) {
            std::string description = root.GetString("description", "unspecified Telegram API error");
            if (description.size() > 240) description.resize(240);
            Log(std::string(method) + " returned Telegram API error: " + description);
            return false;
        }
        if (parsed) *parsed = std::move(root);
        return true;
    } catch (const std::exception&) {
        Log(std::string(method) + " returned invalid JSON");
        return false;
    }
}

bool TelegramAgent::SendText(std::int64_t chatId, const std::string& text,
                             const json::Value* replyMarkup, bool allowDuringShutdown) {
    json::Value body = json::Value::MakeObj();
    body.Set("chat_id", json::Value::MakeInt(chatId));
    body.Set("text", json::Value::MakeStr(text));
    if (replyMarkup) body.Set("reply_markup", *replyMarkup);
    const auto res = Request("sendMessage", {}, body.Dump(), 12, allowDuringShutdown);
    return ApiOk(res, "sendMessage");
}

bool TelegramAgent::SendPhoto(std::int64_t chatId, const std::string& path, const std::string& caption) {
    CURL* curl = ::curl_easy_init();
    if (!curl) return false;
    const std::string url = "https://api.telegram.org/bot" + config_.token + "/sendPhoto";
    CurlBuffer buffer;
    curl_mime* mime = ::curl_mime_init(curl);
    if (!mime) { ::curl_easy_cleanup(curl); return false; }
    curl_mimepart* part = ::curl_mime_addpart(mime);
    if (!part || ::curl_mime_name(part, "chat_id") != CURLE_OK) {
        ::curl_mime_free(mime); ::curl_easy_cleanup(curl); return false;
    }
    const std::string id = std::to_string(chatId);
    if (::curl_mime_data(part, id.c_str(), CURL_ZERO_TERMINATED) != CURLE_OK) {
        ::curl_mime_free(mime); ::curl_easy_cleanup(curl); return false;
    }
    part = ::curl_mime_addpart(mime);
    if (!part || ::curl_mime_name(part, "caption") != CURLE_OK ||
        ::curl_mime_data(part, caption.c_str(), CURL_ZERO_TERMINATED) != CURLE_OK) {
        ::curl_mime_free(mime); ::curl_easy_cleanup(curl); return false;
    }
    part = ::curl_mime_addpart(mime);
    if (!part || ::curl_mime_name(part, "photo") != CURLE_OK ||
        ::curl_mime_filedata(part, path.c_str()) != CURLE_OK) {
        ::curl_mime_free(mime); ::curl_easy_cleanup(curl); return false;
    }
    ::curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    // Keep Bot API credentials off environment-configured forward proxies.
    ::curl_easy_setopt(curl, CURLOPT_PROXY, "");
    ::curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    ::curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWrite);
    ::curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
    ::curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    ::curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    ::curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CurlProgress);
    ::curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stopFlag_);
    ::curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    ::curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    ::curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    ::curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
#if LIBCURL_VERSION_NUM >= 0x075500
    ::curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
#else
    ::curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTPS);
#endif
    ::curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
    ::curl_easy_setopt(curl, CURLOPT_USERAGENT, "NexusPC-Linux/" NEXUS_VERSION);
    const CURLcode code = ::curl_easy_perform(curl);
    long status = 0;
    if (code == CURLE_OK) (void)::curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    ::curl_mime_free(mime);
    ::curl_easy_cleanup(curl);
    if (code != CURLE_OK || status != 200) return false;
    try {
        const auto root = json::Value::Parse(buffer.data);
        return root.GetBool("ok", false);
    } catch (...) { return false; }
}

void TelegramAgent::AnswerCallback(const std::string& callbackId, const std::string& text) {
    json::Value body = json::Value::MakeObj();
    body.Set("callback_query_id", json::Value::MakeStr(callbackId));
    if (!text.empty()) body.Set("text", json::Value::MakeStr(text));
    (void)ApiOk(Request("answerCallbackQuery", {}, body.Dump()), "answerCallbackQuery");
}

void TelegramAgent::Deny(std::int64_t chatId) {
    const auto now = std::chrono::steady_clock::now();
    if (deniedAt_.size() > 512) {
        for (auto it = deniedAt_.begin(); it != deniedAt_.end();) {
            if (now - it->second >= std::chrono::seconds(60)) it = deniedAt_.erase(it);
            else ++it;
        }
        while (deniedAt_.size() > 512) deniedAt_.erase(deniedAt_.begin());
    }
    const auto it = deniedAt_.find(chatId);
    if (it != deniedAt_.end() && now - it->second < std::chrono::seconds(60)) return;
    deniedAt_[chatId] = now;
    (void)SendText(chatId, "⛔ Доступ запрещён. Этот Telegram-аккаунт не привязан к NexusPC.");
}

void TelegramAgent::HandleMessage(const json::Value& message) {
    const auto* chat = message.Find("chat");
    const auto* from = message.Find("from");
    if (!chat || !from) return;
    if (chat->GetString("type") != "private") return;
    const std::int64_t chatId = chat->GetInt("id", 0);
    const std::int64_t userId = from->GetInt("id", 0);
    const std::string text = message.GetString("text", "");
    if (chatId == 0 || userId == 0 || text.empty()) return;

    // /whoami is the only unauthenticated command. It reveals the sender's own ID only.
    if (text.empty() || text.front() != '/') return;
    const std::string command = CommandName(text);
    const std::int64_t messageDate = message.GetInt("date", 0);
    const std::int64_t nowUnix = static_cast<std::int64_t>(std::time(nullptr));
    if (messageDate <= 0 || messageDate > nowUnix + 60 || nowUnix - messageDate > 300) return;
    if (command == "/whoami") {
        (void)SendText(chatId, "Ваш Telegram ID: " + std::to_string(userId) +
            "\nУкажите этот номер в authorizedUserId в локальном config.json, затем перезапустите агент.");
        return;
    }
    if (config_.authorizedUserId <= 0 || userId != config_.authorizedUserId || chatId != config_.authorizedUserId) {
        Deny(chatId);
        return;
    }
    HandleCommand(chatId, userId, command, text);
}

void TelegramAgent::HandleCommand(std::int64_t chatId, std::int64_t userId,
                                  const std::string& command, const std::string&) {
    (void)userId;
    if (command == "/start") {
        const auto keyboard = MakeMenuKeyboard("home");
        (void)SendText(chatId, MenuPageText("home"), &keyboard);
    } else if (command == "/help") {
        const auto keyboard = MakeMenuKeyboard("help");
        (void)SendText(chatId, MenuPageText("help"), &keyboard);
    } else if (command == "/status" || command == "/resources") {
        const auto s = ReadSystemSnapshot();
        std::ostringstream out;
        out << "Состояние компьютера\n"
            << "ЦП: " << std::fixed << std::setprecision(1) << s.cpuPercent << "%\n"
            << "ОЗУ: " << FormatBytes(s.ramUsedBytes) << " / " << FormatBytes(s.ramTotalBytes)
            << " (" << std::setprecision(0) << s.ramPercent << "%)\n"
            << "Аптайм: " << FormatUptime(s.uptimeSeconds) << "\n"
            << "Нагрузка: " << std::setprecision(2) << s.load1 << " / " << s.load5 << " / " << s.load15 << "\n"
            << "Диск /: " << FormatBytes(s.diskFreeBytes) << " свободно из " << FormatBytes(s.diskTotalBytes);
        (void)SendText(chatId, out.str());
    } else if (command == "/device") {
        (void)SendText(chatId, ReadDeviceSummary());
    } else if (command == "/disks") {
        (void)SendText(chatId, ReadDiskSummary());
    } else if (command == "/processes") {
        (void)SendText(chatId, ReadProcessesSummary());
    } else if (command == "/network") {
        (void)SendText(chatId, ReadNetworkSummary());
    } else if (command == "/alerts") {
        const auto kb = MakeToggleKeyboard("alerts:on", "alerts:off", "🔔 Включить", "🔕 Выключить");
        (void)SendText(chatId,
            std::string("🔔 Уведомления о ресурсах: ") + (config_.resourceAlertsEnabled ? "включены" : "выключены") +
            "\nCPU и RAM: порог 90% в течение 60 секунд; сброс тревоги ниже 85%.", &kb);
    } else if (command == "/notifications") {
        const auto kb = MakeToggleKeyboard("lifecycle:on", "lifecycle:off", "🔔 Включить", "🔕 Выключить");
        (void)SendText(chatId,
            std::string("🖥 Уведомления о запуске/завершении работы: ") +
            (config_.lifecycleNotificationsEnabled ? "включены" : "выключены") +
            "\nУведомление Offline отправляется только при обнаруженном штатном завершении systemd. При внезапном отключении питания доставки не будет.", &kb);
    } else if (command == "/screenshot") {
        const std::string path = MakeTempPng();
        if (path.empty()) { (void)SendText(chatId, "Не удалось создать временный файл скриншота."); return; }
        if (!CaptureScreen(path)) {
            ::unlink(path.c_str());
            const auto tempDir = std::filesystem::path(path).parent_path();
            (void)::rmdir(tempDir.c_str());
            (void)SendText(chatId,
                "Не удалось получить снимок экрана. Для Wayland установите grim; для X11 — gnome-screenshot или scrot. "
                "Некоторые Wayland-композиторы ограничивают захват экрана.");
            return;
        }
        const bool sent = SendPhoto(chatId, path, "Скриншот рабочего стола NexusPC Linux");
        ::unlink(path.c_str());
        const auto tempDir = std::filesystem::path(path).parent_path();
        (void)::rmdir(tempDir.c_str());
        if (!sent) (void)SendText(chatId, "Не удалось отправить скриншот в Telegram.");
    } else if (command == "/lock") {
        if (RunCommand({"loginctl", "lock-session"}, 4) || RunCommand({"xdg-screensaver", "lock"}, 4))
            (void)SendText(chatId, "Команда блокировки текущей сессии отправлена.");
        else
            (void)SendText(chatId, "Не удалось заблокировать сессию. Проверьте поддержку loginctl или xdg-screensaver в вашей среде.");
    } else if (command == "/shutdown" || command == "/restart") {
        pending_.nonce = RandomHex(8);
        if (pending_.nonce.empty()) {
            (void)SendText(chatId, "Не удалось получить криптографически стойкое случайное значение. Повторите запрос.");
            return;
        }
        pending_.chatId = chatId;
        pending_.reboot = command == "/restart";
        pending_.expires = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        const std::string action = pending_.reboot ? "перезагрузить" : "выключить";
        const json::Value kb = MakeKeyboard("confirm:" + pending_.nonce, "cancel:" + pending_.nonce,
                                             pending_.reboot ? "Перезагрузить" : "Выключить");
        (void)SendText(chatId, "Подтвердите действие: " + action + " компьютер? Несохранённые данные могут быть потеряны.\nПосле подтверждения начнётся таймер на " +
            std::to_string(config_.shutdownCountdownSec) + " секунд. Его можно отменить командой /cancel.", &kb);
    } else if (command == "/cancel") {
        bool cancelled = false;
        if (pending_.chatId == chatId && !pending_.nonce.empty()) {
            pending_ = {};
            cancelled = true;
        }
        if (scheduled_.chatId == chatId) {
            scheduled_ = {};
            cancelled = true;
        }
        (void)SendText(chatId, cancelled ? "Действие NexusPC отменено." :
            "У NexusPC нет активного подтверждения или таймера. Другие системные задачи приложение не отменяет.");
    } else {
        (void)SendText(chatId, "Неизвестная команда. Отправьте /help.");
    }
}

void TelegramAgent::HandleCallback(const json::Value& callback) {
    const std::string callbackId = callback.GetString("id");
    const auto* from = callback.Find("from");
    const auto* message = callback.Find("message");
    const auto* chat = message ? message->Find("chat") : nullptr;
    if (!from || !chat || chat->GetString("type") != "private") {
        AnswerCallback(callbackId, "Неверный контекст");
        return;
    }
    const std::int64_t userId = from->GetInt("id", 0);
    const std::int64_t chatId = chat->GetInt("id", 0);
    if (userId != config_.authorizedUserId || chatId != config_.authorizedUserId) {
        AnswerCallback(callbackId, "Доступ запрещён");
        return;
    }
    const std::string data = callback.GetString("data");
    if (data.rfind("nav:", 0) == 0) {
        const std::string page = data.substr(4);
        if (page != "home" && page != "diagnostics" && page != "management" &&
            page != "notifications" && page != "help") {
            AnswerCallback(callbackId, "Неизвестный раздел");
            return;
        }
        const std::int64_t messageId = message->GetInt("message_id", 0);
        const std::string pageText = MenuPageText(page);
        const auto keyboard = MakeMenuKeyboard(page);
        json::Value edit = json::Value::MakeObj();
        edit.Set("chat_id", json::Value::MakeInt(chatId));
        edit.Set("message_id", json::Value::MakeInt(messageId));
        edit.Set("text", json::Value::MakeStr(pageText));
        edit.Set("reply_markup", keyboard);
        AnswerCallback(callbackId);
        const auto response = Request("editMessageText", {}, edit.Dump());
        bool edited = ApiOk(response, "editMessageText");
        if (!edited) {
            // Telegram reports HTTP 400 for an idempotent edit of the same page.
            // Do not create another message when the user taps an already-open page.
            try {
                const auto error = json::Value::Parse(response.body);
                edited = error.GetString("description").find("message is not modified") != std::string::npos;
            } catch (const std::exception&) {
                // A transport failure or malformed response uses the fallback below.
            }
        }
        if (!edited) {
            // A deleted or non-editable menu must not break navigation.
            (void)SendText(chatId, pageText, &keyboard);
        }
        return;
    }
    if (data.rfind("menu:", 0) == 0) {
        const std::string key = data.substr(5);
        static const std::map<std::string, std::string> menuCommands = {
            {"status", "/status"}, {"resources", "/resources"}, {"processes", "/processes"},
            {"device", "/device"}, {"disks", "/disks"}, {"network", "/network"},
            {"screenshot", "/screenshot"}, {"lock", "/lock"}, {"shutdown", "/shutdown"},
            {"restart", "/restart"}, {"cancel", "/cancel"}, {"alerts", "/alerts"},
            {"notifications", "/notifications"}
        };
        const auto it = menuCommands.find(key);
        if (it == menuCommands.end()) {
            AnswerCallback(callbackId, "Неизвестная команда");
            return;
        }
        AnswerCallback(callbackId);
        HandleCommand(chatId, userId, it->second, it->second);
        return;
    }
    if (data == "alerts:on" || data == "alerts:off" || data == "lifecycle:on" || data == "lifecycle:off") {
        const bool lifecycle = data.rfind("lifecycle:", 0) == 0;
        const bool enabled = data.ends_with(":on");
        std::string error;
        if (!SaveConfigChange(lifecycle, enabled, error)) {
            AnswerCallback(callbackId, "Не удалось сохранить настройку");
            (void)SendText(chatId, "Не удалось сохранить настройку: " + error);
            return;
        }
        AnswerCallback(callbackId, enabled ? "Включено" : "Выключено");
        (void)SendText(chatId, std::string(lifecycle ? "Уведомления о запуске и выключении " : "Уведомления CPU/RAM ") +
            (enabled ? "включены." : "выключены."));
        return;
    }
    if (data.rfind("confirm:", 0) == 0) {
        const std::string nonce = data.substr(8);
        if (pending_.chatId != chatId || pending_.nonce.empty() || pending_.nonce != nonce ||
            std::chrono::steady_clock::now() >= pending_.expires) {
            pending_ = {};
            AnswerCallback(callbackId, "Подтверждение устарело");
            return;
        }
        scheduled_.chatId = chatId;
        scheduled_.reboot = pending_.reboot;
        scheduled_.executeAt = std::chrono::steady_clock::now() + std::chrono::seconds(config_.shutdownCountdownSec);
        pending_ = {};
        AnswerCallback(callbackId, "Подтверждено");
        (void)SendText(chatId, std::string(scheduled_.reboot ? "Перезагрузка" : "Выключение") +
            " запланировано через " + std::to_string(config_.shutdownCountdownSec) + " секунд. Отмена: /cancel.");
    } else if (data.rfind("cancel:", 0) == 0) {
        const std::string nonce = data.substr(7);
        if (pending_.chatId == chatId && pending_.nonce == nonce) pending_ = {};
        AnswerCallback(callbackId, "Отменено");
        (void)SendText(chatId, "Подтверждение отменено.");
    } else {
        AnswerCallback(callbackId, "Неизвестное действие");
    }
}

void TelegramAgent::HandleUpdate(const json::Value& update) {
    if (const auto* message = update.Find("message")) HandleMessage(*message);
    else if (const auto* callback = update.Find("callback_query")) HandleCallback(*callback);
}

bool TelegramAgent::SaveConfigChange(bool lifecycle, bool enabled, std::string& error) {
    const Config previous = store_.Get();
    Config updated = previous;
    if (lifecycle) updated.lifecycleNotificationsEnabled = enabled;
    else updated.resourceAlertsEnabled = enabled;
    store_.Edit() = updated;
    if (!store_.Save(error)) {
        store_.Edit() = previous;
        return false;
    }
    config_ = store_.Get();
    if (!enabled && !lifecycle) {
        cpuHighSince_.reset();
        ramHighSince_.reset();
        cpuAlertActive_ = false;
        ramAlertActive_ = false;
    }
    return true;
}

void TelegramAgent::CheckResourceAlerts() {
    if (!config_.resourceAlertsEnabled || config_.authorizedUserId <= 0) {
        cpuHighSince_.reset();
        ramHighSince_.reset();
        cpuAlertActive_ = false;
        ramAlertActive_ = false;
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (lastAlertCheck_.time_since_epoch().count() != 0 && now - lastAlertCheck_ < std::chrono::seconds(20)) return;
    lastAlertCheck_ = now;
    const auto snapshot = ReadSystemSnapshot();
    constexpr double highThreshold = 90.0;
    constexpr double recoveryThreshold = 85.0;
    constexpr auto persistence = std::chrono::seconds(60);
    auto check = [&](double value, std::optional<std::chrono::steady_clock::time_point>& highSince,
                     bool& active, const char* metric, const std::string& detail) {
        if (value >= highThreshold) {
            if (!highSince) highSince = now;
            if (!active && now - *highSince >= persistence) {
                if (SendText(config_.authorizedUserId, std::string("⚠️ Высокая нагрузка ") + metric +
                    "\n" + detail + "\nПорог держится не менее 60 секунд.")) active = true;
            }
        } else if (active) {
            if (value < recoveryThreshold) {
                if (SendText(config_.authorizedUserId, std::string("✅ Нагрузка ") + metric +
                    " нормализовалась\n" + detail)) active = false;
                highSince.reset();
            }
        } else {
            highSince.reset();
        }
    };
    std::ostringstream cpu;
    cpu << "Текущая загрузка: " << std::fixed << std::setprecision(0) << snapshot.cpuPercent << "%";
    check(snapshot.cpuPercent, cpuHighSince_, cpuAlertActive_, "CPU", cpu.str());
    std::ostringstream ram;
    ram << "Текущая загрузка: " << std::fixed << std::setprecision(0) << snapshot.ramPercent << "% ("
        << FormatBytes(snapshot.ramUsedBytes) << " из " << FormatBytes(snapshot.ramTotalBytes) << ")";
    check(snapshot.ramPercent, ramHighSince_, ramAlertActive_, "RAM", ram.str());
}

void TelegramAgent::CheckScheduledAction() {
    if (scheduled_.chatId == 0 || std::chrono::steady_clock::now() < scheduled_.executeAt) return;
    const auto action = scheduled_;
    scheduled_ = {};
    (void)SendText(action.chatId, action.reboot ? "Запускаю перезагрузку Linux…" : "Запускаю выключение Linux…");
    const bool ok = RunCommand(action.reboot ? std::vector<std::string>{"systemctl", "reboot"} :
                                                std::vector<std::string>{"systemctl", "poweroff"}, 15);
    if (!ok) {
        (void)SendText(action.chatId,
            "Команда systemctl не выполнена. Проверьте systemd/logind, права polkit и активную пользовательскую сессию.");
    }
}

void TelegramAgent::Run() {
    if (config_.token.empty()) {
        Log("токен не настроен; запустите --configure");
        return;
    }

    // Network-online.target does not guarantee that DNS, routing, or the
    // Telegram API are ready. Retry transient startup failures instead of
    // returning success to systemd and leaving the service stopped.
    const auto isPermanentBootstrapError = [](const HttpResponse& response) {
        if (response.transportOk && (response.status == 400 || response.status == 401 ||
                                     response.status == 403 || response.status == 404)) {
            return true;
        }
        if (response.transportOk && !response.body.empty()) {
            try {
                const auto parsed = json::Value::Parse(response.body);
                const auto code = parsed.GetInt("error_code", 0);
                return code == 400 || code == 401 || code == 403 || code == 404;
            } catch (const std::exception&) {
                // A truncated/invalid response may be transient; retry it.
            }
        }
        return false;
    };
    const auto waitForRetry = [this](int seconds) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        while (!stopFlag_.load() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        return !stopFlag_.load();
    };
    const auto requestBootstrap = [this, &isPermanentBootstrapError, &waitForRetry](
        const char* method, json::Value* parsed) {
        int retrySeconds = 2;
        while (!stopFlag_.load()) {
            const HttpResponse response = Request(method);
            if (ApiOk(response, method, parsed)) return true;
            if (isPermanentBootstrapError(response)) {
                Log(std::string(method) + " returned a permanent authorization/request error; check Bot Token and Bot API configuration");
                return false;
            }
            Log(std::string(method) + " is temporarily unavailable; retrying in " +
                std::to_string(retrySeconds) + " seconds");
            if (!waitForRetry(retrySeconds)) break;
            retrySeconds = std::min(retrySeconds * 2, 30);
        }
        Log(std::string(method) + " startup check cancelled");
        return false;
    };

    json::Value me;
    if (!requestBootstrap("getMe", &me)) return;
    const auto* result = me.Find("result");
    if (!result || !result->GetBool("is_bot", false)) {
        Log("getMe did not return a bot identity");
        return;
    }
    botUsername_ = result->GetString("username");
    Log("бот подключён: @" + botUsername_);

    json::Value webhook;
    if (!requestBootstrap("getWebhookInfo", &webhook)) return;
    const auto* wh = webhook.Find("result");
    if (!wh || !wh->IsObj()) {
        Log("Telegram вернул некорректное состояние webhook; безопасно прекращаю запуск polling");
        return;
    }
    if (!wh->GetString("url").empty()) {
        Log("у бота настроен webhook; NexusPC не будет удалять или менять чужую настройку");
        return;
    }

    json::Value botCommands = json::Value::MakeArr();
    const std::array<std::pair<const char*, const char*>, 16> commandList{{
        {"start", "Открыть главное меню"}, {"whoami", "Показать свой Telegram ID"},
        {"status", "Состояние и ресурсы ПК"}, {"resources", "Подробная статистика"},
        {"device", "Информация об устройстве"}, {"disks", "Свободное место"},
        {"processes", "Топ процессов"}, {"network", "Локальные сетевые адреса"},
        {"alerts", "Уведомления CPU/RAM"}, {"notifications", "Уведомления запуска/выключения"},
        {"screenshot", "Снимок экрана"}, {"lock", "Заблокировать сессию"}, {"shutdown", "Выключить ПК"},
        {"restart", "Перезагрузить ПК"}, {"cancel", "Отменить действие NexusPC"},
        {"help", "Список команд и возможностей"}
    }};
    for (const auto& [name, description] : commandList) {
        json::Value item = json::Value::MakeObj();
        item.Set("command", json::Value::MakeStr(name));
        item.Set("description", json::Value::MakeStr(description));
        botCommands.Push(std::move(item));
    }
    json::Value setCommands = json::Value::MakeObj();
    setCommands.Set("commands", std::move(botCommands));
    (void)ApiOk(Request("setMyCommands", {}, setCommands.Dump()), "setMyCommands");

    auto lastStartupNotificationAttempt = std::chrono::steady_clock::time_point{};
    const auto maybeNotifyStartup = [this, &lastStartupNotificationAttempt] {
        if (!config_.lifecycleNotificationsEnabled || config_.authorizedUserId <= 0 || startupNotified_) return;
        const auto now = std::chrono::steady_clock::now();
        if (lastStartupNotificationAttempt != std::chrono::steady_clock::time_point{} &&
            now - lastStartupNotificationAttempt < std::chrono::seconds(30)) return;
        lastStartupNotificationAttempt = now;
        const auto snapshot = ReadSystemSnapshot();
        const std::string message = "🟢 NexusPC Online\nКомпьютер: " + snapshot.hostname +
            "\nОС: " + snapshot.osName + "\nАптайм: " + FormatUptime(snapshot.uptimeSeconds);
        startupNotified_ = SendText(config_.authorizedUserId, message);
        if (!startupNotified_) Log("Online notification delivery failed; it will be retried after backoff");
    };

    maybeNotifyStartup();
    while (!stopFlag_.load()) {
        maybeNotifyStartup();
        CheckResourceAlerts();
        CheckScheduledAction();
        const bool hasSchedule = scheduled_.chatId != 0;
        const int timeout = hasSchedule ? 1 : 20;
        const std::string query = "?timeout=" + std::to_string(timeout) + "&allowed_updates=%5B%22message%22%2C%22callback_query%22%5D" +
                                  (updateOffset_ ? "&offset=" + std::to_string(updateOffset_) : "");
        json::Value updates;
        const auto response = Request("getUpdates", query, {}, timeout + 8);
        if (response.status == 409) {
            Log("HTTP 409 Conflict: этот Bot Token уже опрашивается другим процессом/компьютером. "
                "Остановите второй агент или используйте отдельный Bot Token для каждого ПК; "
                "до появления Relay один токен нельзя совместно использовать для Windows и Linux.");
            std::this_thread::sleep_for(std::chrono::seconds(5));
            continue;
        }
        if (!ApiOk(response, "getUpdates", &updates)) {
            std::this_thread::sleep_for(std::chrono::seconds(3));
            continue;
        }
        const auto* list = updates.Find("result");
        if (!list || !list->IsArr()) continue;
        for (const auto& item : list->arr) {
            updateOffset_ = std::max(updateOffset_, item.GetInt("update_id", -1) + 1);
            HandleUpdate(item);
            CheckScheduledAction();
            if (stopFlag_.load()) break;
        }
        if (!pending_.nonce.empty() && std::chrono::steady_clock::now() >= pending_.expires) pending_ = {};
    }
    if (startupNotified_ && config_.lifecycleNotificationsEnabled && config_.authorizedUserId > 0 &&
        SystemShutdownIsScheduled()) {
        (void)SendText(config_.authorizedUserId,
            "🔴 NexusPC Offline\nLinux завершает работу или перезагружается.", nullptr, true);
    }
    Log("polling остановлен");
}

} // namespace nexus
