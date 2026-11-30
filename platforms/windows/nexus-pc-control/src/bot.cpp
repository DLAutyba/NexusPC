// Nexus PC Control - Telegram bot service implementation
#include "bot.h"
#include "config.h"
#include "log.h"
#include "util.h"
#include "sysmon.h"
#include "sysproc.h"
#include "syspower.h"
#include "screenshot.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <ctime>
#include <cwchar>
#include <cstdio>
#include <utility>
#include <exception>
#include <bcrypt.h>

namespace bot {

static const char* MOD = "bot";
// Sleep that wakes early when this bot instance is stopped.
static void SleepInterruptible(int ms, const std::atomic<bool>& stopFlag) {
    int slept = 0;
    while (slept < ms) {
        if (stopFlag.load()) return;
        int chunk = std::min(100, ms - slept);
        Sleep(chunk);
        slept += chunk;
    }
}

const wchar_t* StateName(State s) {
    switch (s) {
        case State::Idle:       return L"Отключён";
        case State::NoToken:    return L"Токен не задан";
        case State::Connecting: return L"Подключение...";
        case State::Connected:  return L"Подключено";
        case State::AuthError:  return L"Неверный токен";
        case State::Paused:     return L"Пауза";
    }
    return L"?";
}

Bot::Bot(tg::Client& client) : client_(client) {}

// ---------------------------------------------------------------------------
// Service control
// ---------------------------------------------------------------------------

void Bot::Start() {
    std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
    StartLocked();
}

void Bot::StartLocked() {
    if (running_.load()) return;
    // Reap all previous workers before publishing a new service lifetime.
    if (thread_.joinable()) {
        if (thread_.get_id() == std::this_thread::get_id()) {
            logger::Error(MOD, "Start called from the polling worker; request ignored");
            return;
        }
        thread_.join();
    }
    {
        std::lock_guard<std::mutex> lk(asyncWorkersMutex_);
        for (auto& worker : asyncWorkers_) if (worker.thread.joinable()) worker.thread.join();
        asyncWorkers_.clear();
    }
    bool expected = false;
    if (!running_.compare_exchange_strong(expected, true)) return;
    stopRequested_ = false;
    paused_ = false;
    SetState(State::Connecting);
    try {
        thread_ = std::thread([this]() {
            try {
                ThreadProc();
            } catch (const std::exception& e) {
                running_ = false;
                SetState(State::Idle, L"Внутренняя ошибка фонового агента Telegram.");
                logger::Error(MOD, std::string("unhandled polling-worker exception: ") + e.what());
            } catch (...) {
                running_ = false;
                SetState(State::Idle, L"Неизвестная ошибка фонового агента Telegram.");
                logger::Error(MOD, "unhandled unknown polling-worker exception");
            }
        });
    } catch (...) {
        running_ = false;
        SetState(State::Idle, L"Не удалось создать поток Telegram");
        logger::Error(MOD, "failed to create Telegram polling worker thread");
    }
}

void Bot::Stop() {
    std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
    StopLocked();
}

void Bot::StopLocked() {
    stopRequested_ = true;
    running_ = false;
    client_.Close();   // aborts in-flight long poll immediately
    if (thread_.joinable()) {
        if (thread_.get_id() == std::this_thread::get_id()) {
            logger::Error(MOD, "Stop called from the polling worker; self-join skipped");
        } else {
            thread_.join();
        }
    }
    {
        std::lock_guard<std::mutex> lk(asyncWorkersMutex_);
        for (auto& worker : asyncWorkers_) if (worker.thread.joinable()) worker.thread.join();
        asyncWorkers_.clear();
    }
    {
        std::lock_guard<std::mutex> lk(stateM_);
        // Callback buttons from the previous service lifetime must never
        // remain actionable after Stop/Restart. Keep a confirmed OS shutdown
        // marker so /cancel can still cancel a task this process scheduled.
        pendingActions_.clear();
    }
    SetState(State::Idle);
}

void Bot::NotifySystemShutdown() {
    const auto cfg = config::StoreInstance().Snapshot();
    if (!cfg.lifecycleNotificationsEnabled || cfg.authorizedUserId <= 0) return;

    // Use a dedicated short-lived transport. Stopping the main Bot here would
    // join background workers (for example screenshot delivery) and could
    // delay Windows shutdown for their full request timeout.
    std::wstring token;
    if (!config::StoreInstance().GetToken(token)) {
        logger::Warn(MOD, "shutdown notification skipped: bot token unavailable");
        return;
    }
    tg::Client shutdownClient;
    shutdownClient.Configure(cfg.apiBase.empty() ? L"https://api.telegram.org" : cfg.apiBase,
                             std::move(token), cfg.testMode);
    if (!shutdownClient.Open()) {
        logger::Warn(MOD, "shutdown notification skipped: Telegram connection could not be opened");
        return;
    }
    json::Value payload = json::Value::MakeObj();
    payload.Set("chat_id", json::Value::MakeInt(cfg.authorizedUserId));
    wchar_t hostName[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD hostNameLen = _countof(hostName);
    if (!GetComputerNameW(hostName, &hostNameLen)) hostName[0] = L'\0';
    const std::string notice = "🔴 <b>NexusPC Offline</b>\nКомпьютер: <b>" +
        util::HtmlEscape(util::WideToUtf8(hostName[0] ? hostName : L"Windows PC")) +
        "</b>\nWindows выключает компьютер или перезагружается.\nВремя: " +
        util::HtmlEscape(util::WideToUtf8(util::FormatNowTime()));
    payload.Set("text", json::Value::MakeStr(notice));
    auto response = shutdownClient.SendMessage(payload, 3000);
    if (!response.ApiOk()) logger::Warn(MOD, "best-effort Windows shutdown notification was not delivered");
    shutdownClient.Close();
}

void Bot::Pause() {
    paused_ = true;
    sysmon::MonitorInstance().SetTelegramOnline(false);
    SetState(State::Paused);
}

void Bot::Resume() {
    paused_ = false;
    if (GetState() == State::Paused) SetState(State::Connecting);
}

void Bot::Restart() {
    std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
    StopLocked();
    StartLocked();
}

State Bot::GetState() const {
    std::lock_guard<std::mutex> lk(stateM_);
    return state_;
}

std::wstring Bot::GetStateError() const {
    std::lock_guard<std::mutex> lk(stateM_);
    return stateErr_;
}

std::wstring Bot::GetBotUsername() const {
    std::lock_guard<std::mutex> lk(stateM_);
    return util::Utf8ToWide(identity_.username);
}

uint64_t Bot::GetLastPollTick() const { return lastPollTick_.load(); }

void Bot::SetState(State s, std::wstring err) {
    std::lock_guard<std::mutex> lk(stateM_);
    // Check paused_ under the same lock used to publish the state. This closes
    // the race where a worker checked it before Pause() and wrote Connected
    // after Pause() had already published Paused.
    if (paused_.load() && s != State::Paused && s != State::Idle) {
        s = State::Paused;
        err.clear();
    }
    if (state_ != s || stateErr_ != err) {
        logger::Info(MOD, std::string("state -> ") + std::to_string((int)s) +
                  (err.empty() ? "" : " (" + util::WideToUtf8(err) + ")"));
    }
    state_ = s;
    stateErr_ = std::move(err);
}

// ---------------------------------------------------------------------------
// Pairing
// ---------------------------------------------------------------------------

bool Bot::HasPendingPairRequest() const {
    std::lock_guard<std::mutex> lk(stateM_);
    const uint64_t now = GetTickCount64();
    return pendingPairActive_ && now >= pendingPair_.requestTick &&
           now - pendingPair_.requestTick < 5ULL * 60ULL * 1000ULL;
}

PairRequest Bot::GetPendingPairRequest() const {
    std::lock_guard<std::mutex> lk(stateM_);
    const uint64_t now = GetTickCount64();
    if (!pendingPairActive_ || now < pendingPair_.requestTick ||
        now - pendingPair_.requestTick >= 5ULL * 60ULL * 1000ULL)
        return {};
    return pendingPair_;
}

bool Bot::IsAuthorized(int64_t userId) const {
    auto cfg = config::StoreInstance().Snapshot();
    return cfg.authorizedUserId != 0 && cfg.authorizedUserId == userId;
}

bool Bot::RevokeAuthorization() {
    std::lock_guard<std::mutex> pairCommit(pairCommitMutex_);
    auto cfg = config::StoreInstance().Snapshot();
    cfg.authorizedUserId = 0;
    cfg.authorizedUserName.clear();
    if (!config::StoreInstance().Update(cfg)) {
        logger::Error(MOD, "authorization revoke could not be persisted; authorization remains unchanged");
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(stateM_);
        pairCode_.clear();
        pairCodeValid_ = false;
        pairCodeExpiresTick_ = 0;
        pendingPairActive_ = false;
        pendingActions_.clear();
    }
    logger::Info(MOD, "authorization revoked via UI");
    return true;
}

std::wstring Bot::GeneratePairCode() {
    std::lock_guard<std::mutex> pairCommit(pairCommitMutex_);
    std::lock_guard<std::mutex> lk(stateM_);
    pairCode_ = util::GeneratePairCode();
    pairCodeValid_ = !pairCode_.empty();
    pairCodeExpiresTick_ = pairCodeValid_ ? GetTickCount64() + 5ULL * 60ULL * 1000ULL : 0;
    if (!pairCodeValid_) logger::Error(MOD, "OS secure random generator failed; pairing code not created");
    return pairCode_;
}

std::wstring Bot::GetPairCode() const {
    std::lock_guard<std::mutex> lk(stateM_);
    if (!pairCodeValid_ || GetTickCount64() >= pairCodeExpiresTick_) return L"";
    return pairCode_;
}

void Bot::ClearPairCode() {
    std::lock_guard<std::mutex> pairCommit(pairCommitMutex_);
    std::lock_guard<std::mutex> lk(stateM_);
    pairCode_.clear();
    pairCodeValid_ = false;
    pairCodeExpiresTick_ = 0;
}

bool Bot::ApprovePendingPair(const PairRequest& expected) {
    std::lock_guard<std::mutex> pairCommit(pairCommitMutex_);
    PairRequest req;
    {
        std::lock_guard<std::mutex> lk(stateM_);
        const uint64_t now = GetTickCount64();
        // A delayed dialog may refer to an older request. Never let a stale
        // approval clear or replace a newer request that arrived in the meantime.
        if (!pendingPairActive_ || pendingPair_.userId != expected.userId ||
            pendingPair_.requestTick != expected.requestTick) {
            return false;
        }
        if (now < pendingPair_.requestTick ||
            now - pendingPair_.requestTick >= 5ULL * 60ULL * 1000ULL) {
            pendingPairActive_ = false;
            pairCodeValid_ = false;
            pairCode_.clear();
            pairCodeExpiresTick_ = 0;
            return false;
        }
        req = pendingPair_;
        // Keep the request intact until persistent authorization succeeds.
        // A transient disk/ACL failure must not silently consume the request.
    }
    auto cfg = config::StoreInstance().Snapshot();
    cfg.authorizedUserId = req.userId;
    cfg.authorizedUserName = req.username.empty()
        ? req.firstName
        : (req.firstName + L" (@" + req.username + L")");
    if (!config::StoreInstance().Update(cfg)) {
        logger::Error(MOD, "desktop-approved pairing could not be persisted");
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(stateM_);
        if (pendingPairActive_ && pendingPair_.userId == req.userId &&
            pendingPair_.requestTick == req.requestTick) {
            pendingPairActive_ = false;
            pairCodeValid_ = false;
            pairCode_.clear();
            pairCodeExpiresTick_ = 0;
            pendingActions_.clear();
        }
    }
    logger::Info(MOD, "user paired via desktop approval (id stored, name omitted from log)");

    // Welcome the newly paired user (async: this runs on the UI thread)
    std::string text =
        "✅ <b>Доступ разрешён.</b>\n\n"
        "Теперь этот Telegram-аккаунт привязан к компьютеру. "
        "Отправьте /help для списка команд или /status для проверки.";
    int64_t chatId = req.chatId;
    SendTextAsync(chatId, std::move(text));
    return true;
}

void Bot::DenyPendingPair(const PairRequest& expected) {
    std::lock_guard<std::mutex> pairCommit(pairCommitMutex_);
    PairRequest req;
    {
        std::lock_guard<std::mutex> lk(stateM_);
        const uint64_t now = GetTickCount64();
        if (!pendingPairActive_ || pendingPair_.userId != expected.userId ||
            pendingPair_.requestTick != expected.requestTick || now < pendingPair_.requestTick ||
            now - pendingPair_.requestTick >= 5ULL * 60ULL * 1000ULL) {
            return; // the dialog is stale; never deny a newer request
        }
        req = pendingPair_;
        pendingPairActive_ = false;
        pairCodeValid_ = false;
        pairCode_.clear();
        pairCodeExpiresTick_ = 0;
    }
    // async: runs on the UI thread
    int64_t chatId = req.chatId;
    SendTextAsync(chatId,
        "❌ <b>Запрос доступа отклонён</b> на компьютере. "
        "Если это ваш ПК, подтвердите запрос на его экране.");
    logger::Info(MOD, "pair request denied via desktop dialog");
}

// ---------------------------------------------------------------------------
// Outgoing message helpers
// ---------------------------------------------------------------------------

void Bot::SendTextAsync(int64_t chatId, std::string htmlUtf8) {
    std::lock_guard<std::mutex> lk(asyncWorkersMutex_);
    if (stopRequested_.load()) return;

    // Reap completed workers on each new notification. Without this, the
    // vector retained one joinable std::thread handle per message until exit.
    for (auto it = asyncWorkers_.begin(); it != asyncWorkers_.end();) {
        if (it->done && it->done->load(std::memory_order_acquire)) {
            if (it->thread.joinable()) it->thread.join();
            it = asyncWorkers_.erase(it);
        } else {
            ++it;
        }
    }

    try {
        // Reserve before creating the thread: if allocation fails, no live
        // joinable thread is left in a temporary object during stack unwind.
        asyncWorkers_.reserve(asyncWorkers_.size() + 1);
        auto done = std::make_shared<std::atomic<bool>>(false);
        AsyncWorker worker;
        worker.done = done;
        worker.thread = std::thread([this, chatId, text = std::move(htmlUtf8), done]() {
            try {
                SendText(chatId, text, "");
            } catch (...) {
                logger::Error(MOD, "exception in asynchronous Telegram notification");
            }
            done->store(true, std::memory_order_release);
        });
        asyncWorkers_.push_back(std::move(worker));
    } catch (...) {
        logger::Error(MOD, "failed to create managed notification worker");
    }
}

void Bot::MaybeNotifySystemOnline() {
    try {
        if (lifecycleOnlineNotified_) return;
        const auto cfg = config::StoreInstance().Snapshot();
        if (!cfg.lifecycleNotificationsEnabled || cfg.authorizedUserId <= 0) return;

        const uint64_t now = GetTickCount64();
        if (lastLifecycleNotifyAttemptTick_ != 0 && now >= lastLifecycleNotifyAttemptTick_ &&
            now - lastLifecycleNotifyAttemptTick_ < 30000ULL)
            return;
        lastLifecycleNotifyAttemptTick_ = now;

        wchar_t hostName[MAX_COMPUTERNAME_LENGTH + 1]{};
        DWORD hostNameLen = _countof(hostName);
        if (!GetComputerNameW(hostName, &hostNameLen)) hostName[0] = L'\0';
        const auto uptime = sysmon::MonitorInstance().Get().uptimeSec;
        const std::string notice = "🟢 <b>ПК включён и доступен (NexusPC Online)</b>\nКомпьютер: <b>" +
            util::HtmlEscape(util::WideToUtf8(hostName[0] ? hostName : L"Windows PC")) +
            "</b>\nАптайм Windows: " +
            util::HtmlEscape(util::WideToUtf8(util::FormatUptime(uptime))) +
            "\nАгент NexusPC успешно подключился к Telegram.";

        if (SendText(cfg.authorizedUserId, notice, "")) {
            lifecycleOnlineNotified_ = true;
            logger::Info(MOD, "system online notification delivered");
        } else {
            logger::Warn(MOD, "system online notification will be retried after backoff");
        }
    } catch (const std::exception& e) {
        logger::Error(MOD, std::string("system online notification failed safely: ") + e.what());
    } catch (...) {
        logger::Error(MOD, "system online notification failed with an unknown exception");
    }
}

bool Bot::SendText(int64_t chatId, const std::string& htmlUtf8,
                   const std::string& inlineKbJson) {
    json::Value p = json::Value::MakeObj();
    p.Set("chat_id", json::Value::MakeInt(chatId));
    p.Set("text", json::Value::MakeStr(htmlUtf8));
    p.Set("parse_mode", json::Value::MakeStr("HTML"));
    p.Set("disable_web_page_preview", json::Value::MakeBool(true));
    if (!inlineKbJson.empty()) {
        json::Value kb = json::Value::Parse(inlineKbJson);
        p.Set("reply_markup", std::move(kb));
    }
    auto r = client_.SendMessage(p);
    if (!r.ApiOk()) {
        logger::Warn(MOD, "sendMessage failed: http=" + std::to_string(r.status) +
                  " err=" + std::to_string(r.winError));
        return false;
    }
    return true;
}

bool Bot::SendTyping(int64_t chatId) {
    json::Value p = json::Value::MakeObj();
    p.Set("chat_id", json::Value::MakeInt(chatId));
    p.Set("action", json::Value::MakeStr("typing"));
    auto r = client_.SendChatAction(p);
    return r.ApiOk();
}

json::Value Bot::BuildMenuKb(const std::string& page) {
    auto btn = [](const char* text, const std::string& data) {
        json::Value b = json::Value::MakeObj();
        b.Set("text", json::Value::MakeStr(text));
        b.Set("callback_data", json::Value::MakeStr(data));
        return b;
    };
    auto row = [](std::initializer_list<json::Value> items) {
        json::Value r = json::Value::MakeArr();
        for (auto& i : items) r.Push(std::move(i));
        return r;
    };
    json::Value kb = json::Value::MakeObj();
    json::Value rows = json::Value::MakeArr();
    if (page == "home") {
        rows.Push(row({ btn("📊 Статус", "menu:status") }));
        rows.Push(row({ btn("🧰 Диагностика", "nav:diagnostics"), btn("🎛 Управление", "nav:management") }));
        rows.Push(row({ btn("🔔 Уведомления", "nav:notifications"), btn("❓ Помощь", "nav:help") }));
    } else if (page == "diagnostics") {
        rows.Push(row({ btn("📈 Ресурсы", "menu:resources"), btn("🧠 Процессы", "menu:processes") }));
        rows.Push(row({ btn("🖥 Устройство", "menu:device"), btn("💽 Диски", "menu:disks") }));
        rows.Push(row({ btn("📸 Скриншот", "menu:screenshot") }));
        rows.Push(row({ btn("⬅️ Назад", "nav:home") }));
    } else if (page == "management") {
        rows.Push(row({ btn("🔒 Блокировка", "menu:lock") }));
        rows.Push(row({ btn("🛑 Выключение", "menu:shutdown"), btn("🔄 Перезагрузка", "menu:restart") }));
        rows.Push(row({ btn("↩ Отмена", "menu:cancel") }));
        rows.Push(row({ btn("⬅️ Назад", "nav:home") }));
    } else if (page == "notifications") {
        rows.Push(row({ btn("📈 CPU/RAM", "menu:alerts") }));
        rows.Push(row({ btn("🖥 Запуск/выключение", "menu:notifications") }));
        rows.Push(row({ btn("⬅️ Назад", "nav:home") }));
    } else {
        rows.Push(row({ btn("⬅️ Назад", "nav:home") }));
    }
    kb.Set("inline_keyboard", std::move(rows));
    return kb;
}

bool Bot::ShowMenu(int64_t chatId, int64_t messageId, const std::string& page) {
    if (messageId <= 0) return false;
    std::string title;
    if (page == "home") {
        title = "🖥 <b>Nexus PC Control</b>\nВыберите раздел. Текстовые команды также доступны.";
    } else if (page == "diagnostics") {
        title = "🧰 <b>Диагностика</b>\nСостояние, ресурсы и сведения об устройстве.";
    } else if (page == "management") {
        title = "🎛 <b>Управление компьютером</b>\nВыключение и перезагрузка требуют отдельного подтверждения.";
    } else if (page == "notifications") {
        title = "🔔 <b>Уведомления</b>\nНастройка тревог и сообщений о запуске/завершении работы.";
    } else if (page == "help") {
        title = "❓ <b>Помощь</b>\n/start — меню\n/status — состояние\n/resources — ресурсы\n/processes — процессы\n/device — устройство\n/disks — диски\n/alerts — тревоги CPU/RAM\n/notifications — Online/Offline\n/screenshot — скриншот\n/lock — блокировка\n/shutdown и /restart — действия с подтверждением\n/cancel — отмена";
    } else {
        return false;
    }
    json::Value payload = json::Value::MakeObj();
    payload.Set("chat_id", json::Value::MakeInt(chatId));
    payload.Set("message_id", json::Value::MakeInt(messageId));
    payload.Set("text", json::Value::MakeStr(title));
    payload.Set("parse_mode", json::Value::MakeStr("HTML"));
    payload.Set("disable_web_page_preview", json::Value::MakeBool(true));
    payload.Set("reply_markup", BuildMenuKb(page));
    const auto result = client_.EditMessageText(payload);
    if (result.ApiOk()) return true;
    // Telegram returns HTTP 400 when the user taps the already-open page.
    // Treat that idempotent result as success instead of posting another menu.
    try {
        const auto error = json::Value::Parse(result.body);
        if (error.GetString("description").find("message is not modified") != std::string::npos)
            return true;
    } catch (const std::exception&) {
        // A transport failure or malformed response uses the fallback below.
    }
    // Fallback for deleted or no-longer-editable menu messages.
    return SendText(chatId, title, BuildMenuKb(page).Dump());
}

json::Value Bot::BuildConfirmKb(const std::string& yesData, const std::string& noData,
                                const char* yesText, const char* noText) {
    auto btn = [](const char* text, const std::string& data) {
        json::Value b = json::Value::MakeObj();
        b.Set("text", json::Value::MakeStr(text));
        b.Set("callback_data", json::Value::MakeStr(data));
        return b;
    };
    json::Value kb = json::Value::MakeObj();
    json::Value rows = json::Value::MakeArr();
    json::Value r = json::Value::MakeArr();
    r.Push(btn(yesText, yesData));
    r.Push(btn(noText, noData));
    rows.Push(std::move(r));
    kb.Set("inline_keyboard", std::move(rows));
    return kb;
}

// ---------------------------------------------------------------------------
// Polling thread
// ---------------------------------------------------------------------------

void Bot::ThreadProc() {
    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    struct ComGuard {
        bool initialized;
        ~ComGuard() { if (initialized) CoUninitialize(); }
    } comGuard{SUCCEEDED(comHr)};

    int backoffIdx = 0;
    static const int backoffs[] = { 2, 5, 10, 15, 30, 60 };

    logger::Info(MOD, "polling thread started");

    while (!stopRequested_) {
        if (paused_) {
            SleepInterruptible(500, stopRequested_);
            continue;
        }

        auto cfg = config::StoreInstance().Snapshot();
        if (cfg.tokenEnc.empty()) {
            SetState(State::NoToken);
            SleepInterruptible(1500, stopRequested_);
            continue;
        }

        // (Re)open transport if needed
        if (!client_.IsOpen()) {
            std::wstring token;
            if (!config::StoreInstance().GetToken(token)) {
                SetState(State::AuthError, L"Не удалось расшифровать токен. Введите его заново.");
                SleepInterruptible(5000, stopRequested_);
                continue;
            }
            client_.Configure(cfg.apiBase.empty() ? L"https://api.telegram.org" : cfg.apiBase, std::move(token), cfg.testMode);
            if (!client_.Open()) {
                SetState(State::Connecting, L"Не удалось открыть соединение");
                SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                backoffIdx = std::min(backoffIdx + 1, 5);
                continue;
            }
        }

        // Connection validation loop
        if (GetState() != State::Connected) {
            if (!paused_) SetState(State::Connecting);
            auto me = client_.GetMe();
            if (stopRequested_) break;
            if (paused_) { SetState(State::Paused); continue; }
            if (!me.transportOk) {
                sysmon::MonitorInstance().SetTelegramOnline(false);
                SetState(State::Connecting, L"Сеть недоступна, повторная попытка...");
                SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                backoffIdx = std::min(backoffIdx + 1, 5);
                continue;
            }
            if (me.status == 401 || me.status == 404) {
                SetState(State::AuthError, L"Токен отклонён Telegram (HTTP 401/404). Проверьте токен.");
                sysmon::MonitorInstance().SetTelegramOnline(false);
                SleepInterruptible(15000, stopRequested_);
                continue;
            }
            if (!me.ApiOk()) {
                SetState(State::Connecting, util::Fmt(L"Ошибка Telegram API (HTTP %ld)", me.status));
                SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                backoffIdx = std::min(backoffIdx + 1, 5);
                continue;
            }
            tg::BotIdentity id = tg::ParseGetMe(me.body);
            if (!id.valid) {
                SetState(State::Connecting, L"Некорректный ответ Telegram");
                SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                continue;
            }

            // Long polling and an active webhook cannot be used together. Inspect
            // the bot configuration without deleting or changing the user's webhook.
            auto webhook = client_.GetWebhookInfo();
            if (stopRequested_) break;
            if (paused_) { SetState(State::Paused); continue; }
            if (webhook.ApiOk()) {
                try {
                    const auto hookRoot = json::Value::Parse(webhook.body);
                    const auto* hookResult = hookRoot.Find("result");
                    const std::string hookUrl = hookResult ? hookResult->GetString("url", "") : "";
                    if (!hookUrl.empty()) {
                        SetState(State::AuthError,
                            L"У этого Telegram-бота уже настроен webhook. NexusPC не отключает его автоматически. Используйте отдельного бота или удалите webhook самостоятельно.");
                        sysmon::MonitorInstance().SetTelegramOnline(false);
                        SleepInterruptible(15000, stopRequested_);
                        continue;
                    }
                } catch (const std::exception&) {
                    SetState(State::Connecting, L"Не удалось проверить настройки webhook Telegram");
                    SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                    continue;
                }
            } else {
                // Do not start long polling unless Telegram explicitly confirms
                // that getWebhookInfo succeeded. This avoids disrupting an
                // existing integration when webhook inspection is inconclusive.
                SetState(State::Connecting, L"Не удалось проверить настройки webhook Telegram (API не подтвердил запрос)");
                client_.Close();
                SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
                backoffIdx = std::min(backoffIdx + 1, 5);
                continue;
            }
            {
                std::lock_guard<std::mutex> lk(stateM_);
                identity_ = id;
            }
            // Register commands (non-fatal on failure)
            {
                json::Value p = json::Value::MakeObj();
                auto cmd = [](const char* c, const char* d) {
                    json::Value v = json::Value::MakeObj();
                    v.Set("command", json::Value::MakeStr(c));
                    v.Set("description", json::Value::MakeStr(d));
                    return v;
                };
                json::Value list = json::Value::MakeArr();
                list.Push(cmd("start", "Главное меню и проверка доступа"));
                list.Push(cmd("status", "Состояние компьютера"));
                list.Push(cmd("resources", "Подробно о ресурсах"));
                list.Push(cmd("screenshot", "Скриншот рабочего стола"));
                list.Push(cmd("processes", "Процессы и нагрузка"));
                list.Push(cmd("device", "Информация об этом компьютере"));
                list.Push(cmd("disks", "Локальные диски и свободное место"));
                list.Push(cmd("alerts", "Уведомления о высокой нагрузке CPU/RAM"));
                list.Push(cmd("notifications", "Уведомления о запуске и выключении ПК"));
                list.Push(cmd("lock", "Заблокировать компьютер"));
                list.Push(cmd("shutdown", "Выключение (с подтверждением)"));
                list.Push(cmd("restart", "Перезагрузка (с подтверждением)"));
                list.Push(cmd("cancel", "Отменить выключение/перезагрузку"));
                list.Push(cmd("help", "Список команд"));
                p.Set("commands", std::move(list));
                auto r = client_.SetMyCommands(p);
                logger::Info(MOD, std::string("setMyCommands: ") + (r.ApiOk() ? "ok" : "failed"));
            }
            if (stopRequested_) break;
            if (paused_) { SetState(State::Paused); continue; }
            offset_ = 0;
            backoffIdx = 0;
            SetState(State::Connected);
            sysmon::MonitorInstance().SetTelegramOnline(true);
            MaybeNotifySystemOnline();
            sysmon::MonitorInstance().SetLastPollOk(GetTickCount64());
            lastPollTick_ = GetTickCount64();
        }

        // Long poll
        auto up = client_.GetUpdates(offset_, 25);
        if (stopRequested_) break;
        lastPollTick_ = GetTickCount64();

        // Pause may be requested while getUpdates is in flight. Drop updates
        // returned by that final long-poll and advance their offset so queued
        // commands cannot unexpectedly execute after the user resumes.
        if (paused_) {
            if (up.ApiOk()) {
                try {
                    json::Value pausedRoot = json::Value::Parse(up.body);
                    if (auto* result = pausedRoot.Find("result"); result && result->IsArr()) {
                        for (const auto& update : result->arr) {
                            const int64_t uid = update.GetInt("update_id", 0);
                            if (uid >= offset_) offset_ = uid + 1;
                        }
                    }
                } catch (const std::exception& e) {
                    logger::Error(MOD, std::string("paused update discard parse error: ") + e.what());
                }
            }
            sysmon::MonitorInstance().SetTelegramOnline(false);
            SetState(State::Paused);
            continue;
        }

        if (!up.transportOk) {
            if (up.winError == ERROR_WINHTTP_OPERATION_CANCELLED) break;
            sysmon::MonitorInstance().SetTelegramOnline(false);
            SetState(State::Connecting, L"Соединение потеряно, переподключение...");
            // transport closed by network change - reopen next iteration
            client_.Close();
            SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
            backoffIdx = std::min(backoffIdx + 1, 5);
            continue;
        }
        if (up.status == 401 || up.status == 404) {
            SetState(State::AuthError, L"Токен отклонён Telegram (HTTP 401/404).");
            sysmon::MonitorInstance().SetTelegramOnline(false);
            SleepInterruptible(15000, stopRequested_);
            continue;
        }
        if (up.status == 409) {
            // Another getUpdates consumer (e.g. second app instance)
            SetState(State::Connecting, L"Конфликт getUpdates (409). Бот используется другим приложением?");
            SleepInterruptible(10000, stopRequested_);
            continue;
        }
        if (!up.ApiOk()) {
            SetState(State::Connecting, util::Fmt(L"Ошибка Telegram API (HTTP %ld)", up.status));
            SleepInterruptible(backoffs[backoffIdx] * 1000, stopRequested_);
            backoffIdx = std::min(backoffIdx + 1, 5);
            continue;
        }

        backoffIdx = 0;
        sysmon::MonitorInstance().SetTelegramOnline(true);
        sysmon::MonitorInstance().SetLastPollOk(GetTickCount64());
        if (!paused_ && GetState() != State::Connected) SetState(State::Connected);
        MaybeNotifySystemOnline();

        try {
            json::Value root = json::Value::Parse(up.body);
            if (!root.GetBool("ok", false)) continue;
            auto* result = root.Find("result");
            if (!result || !result->IsArr()) continue;
            for (auto& upd : result->arr) {
                int64_t uid = upd.GetInt("update_id", 0);
                if (uid >= offset_) offset_ = uid + 1;
                if (stopRequested_) break;
                if (paused_) continue; // pause may arrive during a returned batch
                HandleUpdate(upd);
            }
            if (paused_) {
                sysmon::MonitorInstance().SetTelegramOnline(false);
                SetState(State::Paused);
            }
        } catch (const std::exception& e) {
            logger::Error(MOD, std::string("update parse error: ") + e.what());
        }
        if (!paused_ && !stopRequested_ && GetState() == State::Connected) {
            try {
                CheckResourceAlerts();
            } catch (const std::exception& e) {
                logger::Error(MOD, std::string("resource-alert check failed: ") + e.what());
            } catch (...) {
                logger::Error(MOD, "resource-alert check failed with an unknown exception");
            }
        }
    }

    running_ = false;
    logger::Info(MOD, "polling thread exited");
}

// ---------------------------------------------------------------------------
// Update handling
// ---------------------------------------------------------------------------

void Bot::HandleUpdate(const json::Value& update) {
    if (auto* msg = update.Find("message")) {
        HandleMessage(*msg);
    }
    // edited_message is intentionally ignored (stale command edits)
    if (auto* cb = update.Find("callback_query")) {
        HandleCallback(*cb);
    }
}

void Bot::HandleMessage(const json::Value& msg) {
    auto* chat = msg.Find("chat");
    auto* from = msg.Find("from");
    if (!chat || !from) return;

    std::string chatType = chat->GetString("type", "");
    int64_t chatId = chat->GetInt("id", 0);
    int64_t userId = from->GetInt("id", 0);
    if (userId <= 0 || chatId <= 0) return;

    // Ignore groups and channels entirely (privacy + safety requirement)
    if (chatType != "private") {
        logger::Debug(MOD, "ignored non-private chat message");
        return;
    }
    // Telegram private chats should have chat_id == user_id. Enforce this
    // explicitly rather than relying only on chat.type.
    if (chatId != userId) return;

    const int64_t messageDate = msg.GetInt("date", 0);
    const int64_t nowSeconds = static_cast<int64_t>(std::time(nullptr));
    constexpr int64_t kMaxMessageAgeSeconds = 120;
    if (messageDate <= 0 || messageDate < nowSeconds - kMaxMessageAgeSeconds ||
        messageDate > nowSeconds + 30) {
        logger::Debug(MOD, "ignored stale or future-dated Telegram message");
        return;
    }

    std::string text;
    if (auto* t = msg.Find("text")) text = t->str;

    std::wstring firstName = util::Utf8ToWide(from->GetString("first_name", ""));
    std::wstring username = util::Utf8ToWide(from->GetString("username", ""));

    if (text.empty() || text[0] != '/') {
        // plain message from authorized user -> hint
        if (IsAuthorized(userId)) {
            SendText(chatId,
                     "Отправьте /help для списка команд.", "");
        }
        return;
    }

    // Parse "/cmd@BotName args"
    std::string cmd = text.substr(1);
    std::string args;
    size_t sp = cmd.find(' ');
    if (sp != std::string::npos) {
        args = cmd.substr(sp + 1);
        cmd = cmd.substr(0, sp);
    }
    // strip @botname suffix
    size_t at = cmd.find('@');
    if (at != std::string::npos) cmd = cmd.substr(0, at);
    // lowercase
    for (auto& c : cmd) c = (char)tolower((unsigned char)c);

    if (!IsAuthorized(userId)) {
        HandlePairAttempt(userId, firstName, username, chatId, cmd, args);
        return;
    }

    DispatchCommand(chatId, cmd, args, text);
}

void Bot::DispatchCommand(int64_t chatId, const std::string& cmd,
                          const std::string& args, const std::string& rawText) {
    (void)rawText;
    (void)args;
    if (cmd == "start")              { CmdStart(chatId); return; }
    if (cmd == "status")             { CmdStatus(chatId, false); return; }
    if (cmd == "resources")          { CmdStatus(chatId, true); return; }
    if (cmd == "processes")          { CmdProcesses(chatId); return; }
    if (cmd == "device")             { CmdDevice(chatId); return; }
    if (cmd == "disks")              { CmdDisks(chatId); return; }
    if (cmd == "alerts")             { CmdAlerts(chatId); return; }
    if (cmd == "notifications")      { CmdNotifications(chatId); return; }
    if (cmd == "screenshot")         { CmdScreenshot(chatId); return; }
    if (cmd == "lock")               { CmdLock(chatId); return; }
    if (cmd == "shutdown")           { CmdShutdown(chatId, false); return; }
    if (cmd == "restart")            { CmdShutdown(chatId, true); return; }
    if (cmd == "cancel")             { CmdCancel(chatId); return; }
    if (cmd == "help")               { CmdHelp(chatId); return; }
    SendText(chatId, "Неизвестная команда. /help — список команд.", "");
}

void Bot::HandleCallback(const json::Value& cb) {
    auto* cbId = cb.Find("id");
    auto* from = cb.Find("from");
    if (!from) return;
    int64_t fromId = from->GetInt("id", 0);
    std::string data = cb.GetString("data", "");

    auto answerCb = [&](const char* text) {
        if (!cbId) return;
        json::Value p = json::Value::MakeObj();
        p.Set("callback_query_id", *cbId);
        if (text && text[0]) p.Set("text", json::Value::MakeStr(text));
        auto r = client_.AnswerCallbackQuery(p);
        (void)r;
    };

    if (!IsAuthorized(fromId)) {
        logger::Info(MOD, "callback from unauthorized user rejected");
        answerCb("Доступ запрещён");
        return;
    }

    int64_t chatId = 0;
    int64_t msgId = 0;
    std::string chatType;
    if (auto* m = cb.Find("message")) {
        msgId = m->GetInt("message_id", 0);
        if (auto* c = m->Find("chat")) {
            chatId = c->GetInt("id", 0);
            chatType = c->GetString("type", "");
        }
    }
    if (chatType != "private" || chatId == 0 || chatId != fromId) {
        logger::Info(MOD, "callback outside the authorized user's private chat rejected");
        answerCb("Команды доступны только в личном чате с ботом");
        return;
    }
    answerCb(nullptr); // clear the hourglass

    if (data.rfind("nav:", 0) == 0) {
        const std::string page = data.substr(4);
        if (page == "home" || page == "diagnostics" || page == "management" ||
            page == "notifications" || page == "help") {
            (void)ShowMenu(chatId, msgId, page);
        }
        return;
    }

    if (data == "menu:status")      { CmdStatus(chatId, false); return; }
    if (data == "menu:resources")   { CmdStatus(chatId, true); return; }
    if (data == "menu:processes")   { CmdProcesses(chatId); return; }
    if (data == "menu:device")      { CmdDevice(chatId); return; }
    if (data == "menu:disks")       { CmdDisks(chatId); return; }
    if (data == "menu:alerts")      { CmdAlerts(chatId); return; }
    if (data == "menu:notifications") { CmdNotifications(chatId); return; }
    if (data == "menu:screenshot")  { CmdScreenshot(chatId); return; }
    if (data == "menu:lock")        { CmdLock(chatId); return; }
    if (data == "menu:shutdown")    { CmdShutdown(chatId, false); return; }
    if (data == "menu:restart")     { CmdShutdown(chatId, true); return; }
    if (data == "menu:help")        { (void)ShowMenu(chatId, msgId, "help"); return; }
    if (data == "menu:cancel")      { CmdCancel(chatId); return; }
    if (data == "lifecycle:on" || data == "lifecycle:off") {
        auto cfg = config::StoreInstance().Snapshot();
        const bool enable = data == "lifecycle:on";
        cfg.lifecycleNotificationsEnabled = enable;
        if (!config::StoreInstance().Update(cfg)) {
            SendText(chatId, "❌ Не удалось сохранить настройку уведомлений.", "");
            return;
        }
        SendText(chatId, enable
            ? "🔔 Уведомления о запуске и завершении работы включены. Сообщения будут приходить при следующем запуске и подтверждённом завершении сеанса Windows."
            : "🔕 Уведомления о запуске и завершении работы выключены.", "");
        return;
    }
    if (data == "alerts:on" || data == "alerts:off") {
        auto cfg = config::StoreInstance().Snapshot();
        const bool enable = data == "alerts:on";
        cfg.resourceAlertsEnabled = enable;
        if (!config::StoreInstance().Update(cfg)) {
            SendText(chatId, "❌ Не удалось сохранить настройку уведомлений.", "");
            return;
        }
        if (!enable) {
            cpuHighSinceTick_ = ramHighSinceTick_ = 0;
            cpuAlertActive_ = ramAlertActive_ = false;
        }
        SendText(chatId, enable
            ? "🔔 <b>Уведомления включены.</b> Сообщу, если CPU или RAM будут загружены на 90% и выше не менее минуты. Повторные сообщения не отправляются, пока нагрузка не опустится ниже 85%."
            : "🔕 <b>Уведомления выключены.</b>", "");
        return;
    }
    const std::string yesPrefix = "confirm_yes:";
    const std::string noPrefix = "confirm_no:";
    if (data.rfind(yesPrefix, 0) == 0) {
        const std::string id = data.substr(yesPrefix.size());
        bool reboot = false;
        {
            std::lock_guard<std::mutex> lk(stateM_);
            auto it = pendingActions_.find(id);
            if (it != pendingActions_.end()) reboot = it->second.reboot;
        }
        ConfirmAction(chatId, msgId, reboot, id);
        return;
    }
    if (data.rfind(noPrefix, 0) == 0) {
        const std::string id = data.substr(noPrefix.size());
        bool valid = false;
        {
            std::lock_guard<std::mutex> lk(stateM_);
            auto it = pendingActions_.find(id);
            if (it != pendingActions_.end()) {
                valid = it->second.chatId == chatId && GetTickCount64() < it->second.expiresTick;
                pendingActions_.erase(it); // one-shot, including cancellation
            }
        }
        SendText(chatId, valid ? "❌ Отменено." : "⌛ Кнопка устарела или уже использована.", "");
        return;
    }
}

// ---------------------------------------------------------------------------
// Pairing flow for unauthorized users
// ---------------------------------------------------------------------------

void Bot::HandlePairAttempt(int64_t userId, const std::wstring& firstName,
                            const std::wstring& username, int64_t chatId,
                            const std::string& cmd, const std::string& args) {
    std::unique_lock<std::mutex> pairCommit(pairCommitMutex_, std::defer_lock);
    if (cmd == "pair" || cmd == "start" || cmd == "status" || cmd == "help") pairCommit.lock();
    auto cfg = config::StoreInstance().Snapshot();

    if (cfg.authorizedUserId != 0) {
        // Another user is already paired
        if (pairCommit.owns_lock()) pairCommit.unlock();
        ReplyUnauthorized(chatId, firstName);
        return;
    }

    if (cmd == "pair") {
        std::string code = util::Trim(args);
        // Accept the displayed grouping/hyphen and lowercase input, but only
        // compare the normalized ten-character alphabet against the secret.
        std::string normalized;
        normalized.reserve(10);
        for (unsigned char ch : code) {
            if (ch == '-' || ch == ' ' || ch == '\t') continue;
            if (ch >= 'a' && ch <= 'z') ch = static_cast<unsigned char>(ch - 'a' + 'A');
            const bool inGeneratedAlphabet =
                (ch >= 'A' && ch <= 'H') || (ch >= 'J' && ch <= 'N') ||
                (ch >= 'P' && ch <= 'Z') || (ch >= '2' && ch <= '9');
            if (!inGeneratedAlphabet) {
                normalized.clear();
                break;
            }
            normalized.push_back(static_cast<char>(ch));
            if (normalized.size() > 10) { normalized.clear(); break; }
        }
        std::wstring wcode = util::Utf8ToWide(normalized);
        bool ok = false;
        bool blocked = false;
        int remainingSeconds = 0;
        {
            std::lock_guard<std::mutex> lk(stateM_);
            const uint64_t now = GetTickCount64();

            // Expire old per-user entries and cap memory use. A single hostile
            // account must not be able to lock out the legitimate owner.
            for (auto it = pairAttemptsByUser_.begin(); it != pairAttemptsByUser_.end();) {
                const bool old = now >= it->second.lastAttempt &&
                    now - it->second.lastAttempt >= 10ULL * 60ULL * 1000ULL;
                const bool unlocked = now >= it->second.blockedUntil;
                if (old && unlocked) it = pairAttemptsByUser_.erase(it);
                else ++it;
            }

            auto attempt = pairAttemptsByUser_.find(userId);
            if (attempt != pairAttemptsByUser_.end() && attempt->second.blockedUntil > now) {
                blocked = true;
                remainingSeconds = static_cast<int>((attempt->second.blockedUntil - now + 999) / 1000);
            } else {
                if (attempt != pairAttemptsByUser_.end() && attempt->second.blockedUntil != 0 &&
                    attempt->second.blockedUntil <= now) {
                    attempt->second = PairAttemptState{};
                }

                if (pairCodeValid_ && now < pairCodeExpiresTick_ &&
                    !pairCode_.empty() && pairCode_ == wcode) {
                    ok = true;
                    pairAttemptsByUser_.erase(userId);
                    pairCodeValid_ = false;
                    pairCode_.clear();
                    pairCodeExpiresTick_ = 0;
                    pendingPairActive_ = false;
                    pendingActions_.clear();
                } else {
                    if (attempt == pairAttemptsByUser_.end()) {
                        constexpr size_t kMaxPairAttemptUsers = 512;
                        if (pairAttemptsByUser_.size() >= kMaxPairAttemptUsers) {
                            auto oldest = std::min_element(pairAttemptsByUser_.begin(), pairAttemptsByUser_.end(),
                                [](const auto& a, const auto& b) { return a.second.lastAttempt < b.second.lastAttempt; });
                            if (oldest != pairAttemptsByUser_.end()) pairAttemptsByUser_.erase(oldest);
                        }
                        attempt = pairAttemptsByUser_.emplace(userId, PairAttemptState{}).first;
                    }
                    attempt->second.lastAttempt = now;
                    ++attempt->second.failedAttempts;
                    if (attempt->second.failedAttempts >= 5) {
                        attempt->second.blockedUntil = now + 5ULL * 60ULL * 1000ULL;
                        blocked = true;
                        remainingSeconds = 300;
                    }
                }
            }
        }
        if (blocked) {
            pairCommit.unlock();
            SendText(chatId, "⛔ Слишком много неверных попыток. Повторите через " +
                std::to_string(remainingSeconds) + " сек.", "");
        } else if (ok) {
            cfg.authorizedUserId = userId;
            cfg.authorizedUserName = username.empty() ? firstName
                : (firstName + L" (@" + username + L")");
            if (!config::StoreInstance().Update(cfg)) {
                pairCommit.unlock();
                logger::Error(MOD, "code-based pairing could not be persisted");
                SendText(chatId,
                    "❌ Не удалось сохранить привязку на компьютере. Проверьте доступ к папке данных и повторите сопряжение.", "");
                return;
            }
            pairCommit.unlock();
            logger::Info(MOD, "user paired via /pair code");
            SendText(chatId,
                "✅ <b>Сопряжение выполнено.</b>\n\n"
                "Этот Telegram-аккаунт теперь управляет компьютером.\n"
                "Отправьте /help для списка команд.", "");
        } else {
            pairCommit.unlock();
            logger::Info(MOD, "invalid or expired pair code entered");
            SendText(chatId,
                "❌ <b>Неверный или истёкший код сопряжения.</b>\n"
                "Создайте новый код в приложении Nexus PC Control.", "");
        }
        return;
    }

    if (cmd == "start" || cmd == "status" || cmd == "help") {
        // Create/refresh a pending pair request and notify the desktop
        PairRequest req;
        req.userId = userId;
        req.firstName = firstName;
        req.username = username;
        req.chatId = chatId;
        req.requestTick = GetTickCount64();

        bool requestAlreadyPending = false;
        bool belongsToAnotherUser = false;
        {
            std::lock_guard<std::mutex> lk(stateM_);
            const uint64_t now = GetTickCount64();
            if (pendingPairActive_ && now >= pendingPair_.requestTick &&
                now - pendingPair_.requestTick < 5ULL * 60ULL * 1000ULL) {
                requestAlreadyPending = true;
                belongsToAnotherUser = pendingPair_.userId != userId;
                if (!belongsToAnotherUser) req.dialogShown = pendingPair_.dialogShown;
            } else {
                pendingPair_ = req;
                pendingPairActive_ = true;
                // A new remote request may rotate an expired code, but must not
                // reset failed-attempt counters or a lockout. Only a physical
                // action in the desktop UI may clear that protection.
                pairCode_ = util::GeneratePairCode();
                pairCodeValid_ = !pairCode_.empty();
                pairCodeExpiresTick_ = pairCodeValid_ ? now + 5ULL * 60ULL * 1000ULL : 0;
                req = pendingPair_;
                if (!pairCodeValid_) logger::Error(MOD, "OS secure random generator failed during pairing request");
            }
        }
        if (pairCommit.owns_lock()) pairCommit.unlock();

        if (belongsToAnotherUser) {
            SendText(chatId,
                "⌛ На компьютере уже ожидает решения другой запрос сопряжения. "
                "Повторите позже или попросите владельца открыть раздел «Безопасность».", "");
            return;
        }

        if (!requestAlreadyPending) {
            logger::Info(MOD, "pair request created (unpaired user sent /start)");
            if (onPairRequest) {
                PairRequest copy;
                {
                    std::lock_guard<std::mutex> lk(stateM_);
                    copy = pendingPair_;
                }
                onPairRequest(copy);
            }
        }

        SendText(chatId,
            "🔐 <b>Доступ к компьютеру ещё не выдан.</b>\n\n"
            "Запрос отправлен на компьютер. Подтвердите его на экране ПК "
            "(кнопка «Разрешить» в диалоге Nexus PC Control).\n\n"
            "Альтернатива: код сопряжения отображается в приложении на компьютере "
            "(раздел «Безопасность»). Отправьте его командой\n"
            "<code>/pair КОД</code>", "");
        return;
    }

    // Any other command from unpaired user
    ReplyUnauthorized(chatId, firstName);
}

void Bot::ReplyUnauthorized(int64_t chatId, const std::wstring& name) {
    (void)name;
    // Rate limit: one denial per minute per chat
    uint64_t now = GetTickCount64();
    if (denyTimes_.size() > 512) {
        for (auto it = denyTimes_.begin(); it != denyTimes_.end();) {
            if (now >= it->second && now - it->second >= 60000) it = denyTimes_.erase(it);
            else ++it;
        }
        while (denyTimes_.size() > 512) denyTimes_.erase(denyTimes_.begin());
    }
    auto it = denyTimes_.find(chatId);
    if (it != denyTimes_.end() && now - it->second < 60000) {
        logger::Debug(MOD, "unauthorized access suppressed (rate limit)");
        return;
    }
    denyTimes_[chatId] = now;
    logger::Info(MOD, "unauthorized access rejected");
    SendText(chatId,
        "⛔ <b>Доступ запрещён.</b>\n"
        "Этот бот не привязан к вашему аккаунту. Владелец компьютера может "
        "выдать доступ из приложения Nexus PC Control.", "");
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

void Bot::CmdStart(int64_t chatId) {
    std::string kb;
    {
        json::Value kbv = BuildMenuKb("home");
        kb = kbv.Dump();
    }
    SendText(chatId,
        "🖥 <b>Nexus PC Control</b>\n\n"
        "Бот подключён к вашему компьютеру. Выберите один из четырёх разделов.\n\n"
        "Команды также доступны текстом. Выключение и перезагрузка требуют подтверждения.",
        kb);
}

void Bot::CmdStatus(int64_t chatId, bool detailed) {
    auto s = sysmon::MonitorInstance().Get();

    const char* stateStr =
        s.net == sysmon::NetState::Online ? "Онлайн" :
        s.net == sysmon::NetState::Offline ? "Оффлайн (нет интернета)" : "Неизвестно";
    const char* tgStr =
        s.tg == sysmon::TgState::Online ? "Подключено ✅" : "Отключено ❌";

    std::string out;
    out.reserve(512);
    out += "🖥 <b>";
    out += detailed ? "Ресурсы компьютера" : "Состояние компьютера";
    out += "</b>\n";
    out += "▪ Состояние: <b>" + std::string(stateStr) + "</b>\n";
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "▪ ЦП: <b>%.0f%%</b>\n", s.cpuPercent);
        out += buf;
    }
    {
        char buf[96];
        snprintf(buf, sizeof(buf), "▪ ОЗУ: <b>%s из %s (%.0f%%)</b>\n",
                 util::WideToUtf8(util::FormatBytesGB(s.ramUsedBytes)).c_str(),
                 util::WideToUtf8(util::FormatBytesGB(s.ramTotalBytes)).c_str(),
                 s.ramPercent);
        out += buf;
    }
    out += "▪ Время работы: <b>" + util::WideToUtf8(util::FormatUptime(s.uptimeSec)) + "</b>\n";
    if (detailed) {
        // Extra detail: processes count + C: free space
        auto procs = sysproc::Enumerate();
        ULARGE_INTEGER freeB{}, totalB{};
        if (GetDiskFreeSpaceExW(L"C:\\", &freeB, &totalB, nullptr)) {
            out += "▪ Диск C:: <b>" + util::WideToUtf8(util::FormatBytesGB(freeB.QuadPart)) +
                   " свободно из " + util::WideToUtf8(util::FormatBytesGB(totalB.QuadPart)) + "</b>\n";
        }
        out += "▪ Процессов запущено: <b>" + std::to_string(procs.size()) + "</b>\n";
        out += "▪ Логических процессоров: <b>" + std::to_string(util::NumProcessors()) + "</b>\n";
        auto cfg = config::StoreInstance().Snapshot();
        if (!cfg.deviceId.empty())
            out += "▪ ID устройства: <code>" + util::HtmlEscape(cfg.deviceId) + "</code>\n";
    }
    out += "▪ Сеть: <b>" + std::string(stateStr) + "</b>\n";
    out += "▪ Telegram: <b>" + std::string(tgStr) + "</b>\n";
    out += "\n🕒 " + util::WideToUtf8(util::FormatNowTime());

    SendText(chatId, out, "");
}

void Bot::CmdDevice(int64_t chatId) {
    const auto cfg = config::StoreInstance().Snapshot();
    wchar_t computerName[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD computerNameChars = _countof(computerName);
    if (!GetComputerNameW(computerName, &computerNameChars))
        computerName[0] = L'\0';
    std::wstring displayComputerName = computerName;
    if (displayComputerName.empty()) displayComputerName = L"Неизвестно";

    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    const wchar_t* architecture = L"Неизвестная архитектура";
    switch (si.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: architecture = L"x64 (AMD64)"; break;
        case PROCESSOR_ARCHITECTURE_ARM64: architecture = L"ARM64"; break;
        case PROCESSOR_ARCHITECTURE_INTEL: architecture = L"x86"; break;
        default: break;
    }

    const std::string safeName = util::HtmlEscape(util::WideToUtf8(displayComputerName));
    const std::string rawId = cfg.deviceId.empty() ? std::string("ID пока недоступен") : cfg.deviceId;
    const std::string safeId = util::HtmlEscape(rawId);
    const auto snapshot = sysmon::MonitorInstance().Get();
    std::string out;
    out.reserve(640);
    out += "🖥 <b>Это устройство</b>\n\n";
    out += "▪ Имя ПК: <b>" + safeName + "</b>\n";
    out += "▪ ID установки: <code>" + safeId + "</code>\n";
    out += "▪ Архитектура: <b>" + util::HtmlEscape(util::WideToUtf8(architecture)) + "</b>\n";
    out += "▪ Логических процессоров: <b>" + std::to_string(si.dwNumberOfProcessors) + "</b>\n";
    out += "▪ ОЗУ: <b>" + util::WideToUtf8(util::FormatBytesGB(snapshot.ramTotalBytes)) + "</b>\n";
    out += "▪ Время работы: <b>" + util::WideToUtf8(util::FormatUptime(snapshot.uptimeSec)) + "</b>\n\n";
    out += "<i>ID постоянный для этой установки. Код сопряжения — отдельный временный секрет.</i>";
    SendText(chatId, out, "");
}

void Bot::CmdDisks(int64_t chatId) {
    const DWORD mask = GetLogicalDrives();
    if (mask == 0) {
        SendText(chatId, "❌ Не удалось получить список дисков Windows.", "");
        return;
    }

    std::string out = "💽 <b>Локальные диски</b>\n\n";
    unsigned found = 0;
    for (unsigned index = 0; index < 26; ++index) {
        if ((mask & (1u << index)) == 0) continue;
        wchar_t root[] = { static_cast<wchar_t>(L'A' + index), L':', L'\\', L'\0' };
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;

        ULARGE_INTEGER freeAvailable{}, totalBytes{}, totalFree{};
        if (!GetDiskFreeSpaceExW(root, &freeAvailable, &totalBytes, &totalFree) || totalBytes.QuadPart == 0)
            continue;

        wchar_t volumeLabel[MAX_PATH]{};
        GetVolumeInformationW(root, volumeLabel, _countof(volumeLabel), nullptr, nullptr, nullptr, nullptr, 0);
        const double freePercent = 100.0 * static_cast<double>(freeAvailable.QuadPart) /
                                   static_cast<double>(totalBytes.QuadPart);
        const double usedPercent = std::clamp(100.0 - freePercent, 0.0, 100.0);
        wchar_t driveLabel[8]{};
        std::swprintf(driveLabel, _countof(driveLabel), L"%c:", static_cast<int>(L'A' + index));

        out += "▪ <b>" + util::HtmlEscape(util::WideToUtf8(driveLabel)) + "</b>";
        if (volumeLabel[0])
            out += " — " + util::HtmlEscape(util::WideToUtf8(volumeLabel));
        out += "\n";
        out += "  Свободно: <b>" + util::WideToUtf8(util::FormatBytesGB(freeAvailable.QuadPart)) +
               "</b> из " + util::WideToUtf8(util::FormatBytesGB(totalBytes.QuadPart));
        wchar_t percent[24]{};
        std::swprintf(percent, _countof(percent), L" (%.0f%% занято)", usedPercent);
        out += util::WideToUtf8(percent) + "\n\n";
        ++found;
    }

    if (found == 0) {
        out += "Windows не вернула доступных локальных дисков с данными о свободном месте.";
    } else {
        out += "<i>Данные получены из Windows API; съёмные и сетевые диски не включены.</i>";
    }
    SendText(chatId, out, "");
}

void Bot::CmdAlerts(int64_t chatId) {
    const auto cfg = config::StoreInstance().Snapshot();
    auto btn = [](const char* text, const char* data) {
        json::Value b = json::Value::MakeObj();
        b.Set("text", json::Value::MakeStr(text));
        b.Set("callback_data", json::Value::MakeStr(data));
        return b;
    };
    json::Value row = json::Value::MakeArr();
    row.Push(btn("🔔 Включить", "alerts:on"));
    row.Push(btn("🔕 Выключить", "alerts:off"));
    json::Value rows = json::Value::MakeArr();
    rows.Push(std::move(row));
    json::Value back = json::Value::MakeArr();
    back.Push(btn("⬅️ Назад к меню", "nav:notifications"));
    rows.Push(std::move(back));
    json::Value kb = json::Value::MakeObj();
    kb.Set("inline_keyboard", std::move(rows));

    const char* status = cfg.resourceAlertsEnabled ? "Включены ✅" : "Выключены";
    SendText(chatId,
        "🔔 <b>Уведомления о ресурсах</b>\n\n"
        "Состояние: <b>" + std::string(status) + "</b>\n\n"
        "• CPU: 90% и выше в течение 60 секунд\n"
        "• RAM: 90% и выше в течение 60 секунд\n"
        "• Сброс тревоги: нагрузка ниже 85%\n\n"
        "Уведомления отправляются только этому сопряжённому Telegram-аккаунту.", kb.Dump());
}

void Bot::CmdNotifications(int64_t chatId) {
    const auto cfg = config::StoreInstance().Snapshot();
    auto btn = [](const char* text, const char* data) {
        json::Value b = json::Value::MakeObj();
        b.Set("text", json::Value::MakeStr(text));
        b.Set("callback_data", json::Value::MakeStr(data));
        return b;
    };
    json::Value row = json::Value::MakeArr();
    row.Push(btn("🔔 Включить", "lifecycle:on"));
    row.Push(btn("🔕 Выключить", "lifecycle:off"));
    json::Value rows = json::Value::MakeArr();
    rows.Push(std::move(row));
    json::Value back = json::Value::MakeArr();
    back.Push(btn("⬅️ Назад к меню", "nav:notifications"));
    rows.Push(std::move(back));
    json::Value kb = json::Value::MakeObj();
    kb.Set("inline_keyboard", std::move(rows));
    SendText(chatId,
        "🖥 <b>Уведомления о состоянии ПК</b>\n\nСостояние: <b>" +
        std::string(cfg.lifecycleNotificationsEnabled ? "Включены ✅" : "Выключены") +
        "</b>\n\nПри первом успешном подключении после старта NexusPC сообщит, что компьютер Online. "
        "При подтверждённом завершении сеанса Windows отправится best-effort сообщение Offline. "
        "Доставка при внезапном отключении электричества не гарантируется.", kb.Dump());
}

void Bot::CheckResourceAlerts() {
    const auto cfg = config::StoreInstance().Snapshot();
    const uint64_t now = GetTickCount64();
    if (!cfg.resourceAlertsEnabled || cfg.authorizedUserId <= 0) {
        cpuHighSinceTick_ = ramHighSinceTick_ = 0;
        cpuAlertActive_ = ramAlertActive_ = false;
        return;
    }
    // getUpdates long polling already wakes approximately every 25 seconds.
    // Rate-limit checks to avoid extra work and repeated notifications.
    if (lastResourceAlertCheckTick_ != 0 && now >= lastResourceAlertCheckTick_ &&
        now - lastResourceAlertCheckTick_ < 20000ULL)
        return;
    lastResourceAlertCheckTick_ = now;

    const auto snap = sysmon::MonitorInstance().Get();
    const int64_t chatId = cfg.authorizedUserId; // private chat ID equals the authorized user ID
    constexpr double kHighThreshold = 90.0;
    constexpr double kRecoveryThreshold = 85.0;
    constexpr uint64_t kPersistMs = 60000ULL;

    auto checkMetric = [&](double value, uint64_t& highSince, bool& alertActive,
                           const char* label, const char* formatted) {
        if (value >= kHighThreshold) {
            if (highSince == 0) highSince = now;
            if (!alertActive && now >= highSince && now - highSince >= kPersistMs) {
                if (SendText(chatId, std::string("⚠️ <b>Высокая нагрузка ") + label + "</b>\n" +
                    formatted + "\nНагрузка держится высокой не менее минуты." , ""))
                    alertActive = true;
            }
        } else if (alertActive) {
            // Hysteresis after an alert: only recover below 85% to avoid flapping.
            if (value < kRecoveryThreshold) {
                highSince = 0;
                if (SendText(chatId, std::string("✅ <b>Нагрузка ") + label + " нормализовалась.</b>\n" +
                    formatted, ""))
                    alertActive = false;
            }
        } else {
            // Before an alert, >=90% must remain continuous for the whole interval.
            // A dip to 89% resets the timer; it must not accumulate separate spikes.
            highSince = 0;
        }
    };

    char cpuText[96]{};
    std::snprintf(cpuText, sizeof(cpuText), "Текущая загрузка: %.0f%%", snap.cpuPercent);
    checkMetric(snap.cpuPercent, cpuHighSinceTick_, cpuAlertActive_, "CPU", cpuText);

    char ramText[160]{};
    std::snprintf(ramText, sizeof(ramText), "Текущая загрузка: %.0f%% (%s из %s)",
        snap.ramPercent,
        util::WideToUtf8(util::FormatBytesGB(snap.ramUsedBytes)).c_str(),
        util::WideToUtf8(util::FormatBytesGB(snap.ramTotalBytes)).c_str());
    checkMetric(snap.ramPercent, ramHighSinceTick_, ramAlertActive_, "RAM", ramText);
}

void Bot::CmdProcesses(int64_t chatId) {
    SendTyping(chatId);
    auto procs = sysproc::SampleWithCpu(1000, 15);
    std::string out = "🧠 <b>Топ процессов по ЦП</b>\n<pre>";
    // monospace table
    out += "ЦП    ОЗУ,МБ  PID    Имя\n";
    out += "-----------------------------\n";
    for (auto& p : procs) {
        wchar_t line[256]{};
        std::swprintf(line, _countof(line), L"%4.1f%% %7.0f %6lu %ls",
                     p.cpuPercent, p.ramMb, static_cast<unsigned long>(p.pid),
                     p.name.c_str());
        out += util::HtmlEscape(util::WideToUtf8(std::wstring(line))) + "\n";
    }
    out += "</pre>";
    SendText(chatId, out, "");
}

void Bot::CmdScreenshot(int64_t chatId) {
    auto r = screenshot::CaptureToTempFile();
    if (r.status == screenshot::Status::Ok) {
        std::string caption = "📸 Скриншот рабочего стола — " + util::WideToUtf8(util::FormatNowTime());
        auto resp = client_.SendPhoto(chatId, r.filePath, caption, "");
        if (!DeleteFileW(r.filePath.c_str())) {
            const DWORD deleteError = GetLastError();
            if (deleteError != ERROR_FILE_NOT_FOUND &&
                !MoveFileExW(r.filePath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
                logger::Error(MOD, "temporary screenshot cleanup failed: delete=" +
                    std::to_string(deleteError) + " schedule=" + std::to_string(GetLastError()));
            } else if (deleteError != ERROR_FILE_NOT_FOUND) {
                logger::Warn(MOD, "temporary screenshot deletion deferred until Windows restart");
            }
        }
        if (!resp.ApiOk()) {
            logger::Warn(MOD, "sendPhoto failed: http=" + std::to_string(resp.status) +
                " win=" + std::to_string(resp.winError));
            if (resp.winError == ERROR_FILE_TOO_LARGE) {
                SendText(chatId, "❌ Скриншот превышает допустимый размер Telegram. Уменьшите разрешение экрана и повторите попытку.", "");
            } else {
                SendText(chatId, "❌ Не удалось отправить скриншот. Повторите попытку.", "");
            }
        } else {
            logger::Info(MOD, "screenshot delivery completed; temporary-file cleanup was attempted");
        }
    } else {
        // Clear report why screenshots are unavailable
        std::string err = util::WideToUtf8(r.error);
        if (err.empty()) err = "Не удалось сделать скриншот.";
        SendText(chatId, "❌ " + err, "");
    }
}

void Bot::CmdLock(int64_t chatId) {
    auto cfg = config::StoreInstance().Snapshot();
    if (cfg.testMode) {
        logger::Info(MOD, "TEST MODE: lock suppressed");
        SendText(chatId, "🧪 [Тестовый режим] Команда блокировки получена (реальная блокировка не выполнялась).", "");
        return;
    }
    SendText(chatId, "🔒 Блокирую компьютер...", "");
    auto r = syspower::LockWorkstation();
    if (!r.ok)
        SendText(chatId, "❌ " + util::WideToUtf8(r.error), "");
}

std::string Bot::CreateActionId() {
    UCHAR bytes[8]{};
    if (BCryptGenRandom(nullptr, bytes, static_cast<ULONG>(sizeof(bytes)),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        SecureZeroMemory(bytes, sizeof(bytes));
        return {};
    }
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(sizeof(bytes) * 2);
    for (UCHAR b : bytes) { out.push_back(hex[b >> 4]); out.push_back(hex[b & 0x0F]); }
    SecureZeroMemory(bytes, sizeof(bytes));
    return out;
}

void Bot::CmdShutdown(int64_t chatId, bool reboot) {
    const std::string actionId = CreateActionId();
    if (actionId.empty()) {
        SendText(chatId, "❌ Не удалось создать безопасное подтверждение. Повторите запрос.", "");
        logger::Error(MOD, "OS secure random generator failed for power confirmation");
        return;
    }
    const uint64_t now = GetTickCount64();
    {
        std::lock_guard<std::mutex> lk(stateM_);
        // A fresh power request supersedes every previous confirmation.
        // This keeps the map bounded and prevents an old button from remaining
        // actionable after the owner has asked for a different operation.
        pendingActions_.clear();
        pendingActions_[actionId] = PendingAction{ reboot, chatId, now + 60ULL * 1000ULL };
    }
    const std::string kb = BuildConfirmKb(
        "confirm_yes:" + actionId, "confirm_no:" + actionId,
        reboot ? "🔄 Да, перезагрузить" : "🛑 Да, выключить", "❌ Отмена").Dump();

    if (reboot) {
        SendText(chatId,
            "⚠️ <b>Вы действительно хотите перезагрузить компьютер?</b>\n"
            "Все несохранённые документы могут быть потеряны. "
            "После подтверждения будет запущен таймер на " +
            std::to_string(config::StoreInstance().Snapshot().shutdownCountdownSec) +
            " с. Отмена: /cancel или кнопка на экране ПК.",
            kb);
    } else {
        SendText(chatId,
            "⚠️ <b>Вы действительно хотите выключить компьютер?</b>\n"
            "Все несохранённые документы могут быть потеряны. "
            "После подтверждения будет запущен таймер на " +
            std::to_string(config::StoreInstance().Snapshot().shutdownCountdownSec) +
            " с. Отмена: /cancel или кнопка на экране ПК.",
            kb);
    }
}

void Bot::ConfirmAction(int64_t chatId, int64_t msgId, bool reboot, const std::string& actionId) {
    bool accepted = false;
    {
        std::lock_guard<std::mutex> lk(stateM_);
        auto it = pendingActions_.find(actionId);
        if (it != pendingActions_.end()) {
            accepted = it->second.chatId == chatId && it->second.reboot == reboot &&
                       GetTickCount64() < it->second.expiresTick;
            pendingActions_.erase(it); // confirmation identifiers are strictly one-use
        }
    }
    if (!accepted) {
        SendText(chatId, "⌛ Это подтверждение устарело или уже использовано. Запросите действие заново.", "");
        return;
    }
    auto cfg = config::StoreInstance().Snapshot();
    int timeout = cfg.shutdownCountdownSec;

    if (cfg.testMode) {
        logger::Info(MOD, std::string("TEST MODE: ") + (reboot ? "restart" : "shutdown") +
                  " suppressed after confirmation");
        SendText(chatId,
            std::string("🧪 [Тестовый режим] ") +
            (reboot ? "Перезагрузка" : "Выключение") +
            " было бы запущено с таймером " + std::to_string(timeout) +
            " с. Реальная команда НЕ выполнялась.", "");
        return;
    }

    auto r = syspower::InitiateShutdown(timeout, reboot);
    if (r.ok) {
        {
            std::lock_guard<std::mutex> lk(stateM_);
            ownShutdownPending_ = true;
            ownShutdownUntilTick_ = GetTickCount64() +
                static_cast<uint64_t>(timeout) * 1000ULL + 5000ULL;
        }
        SendText(chatId,
            "⏳ <b>" + std::string(reboot ? "Перезагрузка" : "Выключение") +
            " через " + std::to_string(timeout) + " с.</b>\n"
            "На экране компьютера отображается таймер Windows.\n"
            "Отменить: /cancel", "");
    } else {
        SendText(chatId, "❌ " + util::WideToUtf8(r.error), "");
    }
    (void)msgId;
}

void Bot::CmdCancel(int64_t chatId) {
    // /cancel invalidates unconfirmed buttons and only aborts a shutdown that
    // this process successfully scheduled. Never cancel an unrelated Windows task.
    bool ours = false;
    {
        std::lock_guard<std::mutex> lk(stateM_);
        pendingActions_.clear();
        const uint64_t now = GetTickCount64();
        if (ownShutdownPending_ && now < ownShutdownUntilTick_) {
            ours = true;
        } else {
            ownShutdownPending_ = false;
            ownShutdownUntilTick_ = 0;
        }
    }

    auto cfg = config::StoreInstance().Snapshot();
    if (cfg.testMode) {
        logger::Info(MOD, "TEST MODE: cancel acknowledged");
        SendText(chatId, "🧪 [Тестовый режим] Отмена получена (реальной задачи не было).", "");
        return;
    }
    if (!ours) {
        SendText(chatId,
            "NexusPC не запускал активное выключение или перезагрузку (или срок отмены истёк). "
            "Чужие запланированные задачи Windows приложение не отменяет.", "");
        return;
    }
    auto r = syspower::AbortShutdown();
    if (r.ok) {
        {
            std::lock_guard<std::mutex> lk(stateM_);
            ownShutdownPending_ = false;
            ownShutdownUntilTick_ = 0;
        }
        SendText(chatId, "✅ <b>Запущенное NexusPC выключение/перезагрузка отменены.</b>", "");
    } else {
        SendText(chatId, "❌ Не удалось отменить задачу Windows: " + util::WideToUtf8(r.error), "");
    }
}

void Bot::CmdHelp(int64_t chatId) {
    SendText(chatId,
        "🆘 <b>Доступные команды</b>\n\n"
        "/start — главное меню с кнопками\n"
        "/status — состояние ПК, ЦП, ОЗУ, аптайм\n"
        "/resources — подробная статистика ресурсов\n"
        "/screenshot — скриншот рабочего стола\n"
        "/processes — топ процессов по нагрузке\n"
        "/device — информация и постоянный ID этого ПК\n"
        "/disks — список локальных дисков и свободное место\n"
        "/alerts — включить/выключить уведомления CPU/RAM\n"
        "/notifications — уведомления о запуске/выключении ПК\n"
        "/lock — заблокировать компьютер\n"
        "/shutdown — выключение (с подтверждением)\n"
        "/restart — перезагрузка (с подтверждением)\n"
        "/cancel — отменить выключение/перезагрузку\n"
        "/help — этот список\n\n"
        "⚠️ Команды работают только с привязанным аккаунтом.",
        "");
}

} // namespace bot
