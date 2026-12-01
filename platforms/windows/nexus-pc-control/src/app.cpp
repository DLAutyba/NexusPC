// Nexus PC Control - application glue implementation
#include "app.h"
#include "log.h"
#include "util.h"
#include "ui/window.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <thread>
#include <exception>

namespace app {

static const char* MOD = "app";

std::wstring GetExePath() {
    std::vector<wchar_t> buf(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0 || n >= buf.size()) return {};
    return std::wstring(buf.data(), n);
}

bool IsAutostartEnabled() {
    HKEY h;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_READ, &h) != ERROR_SUCCESS)
        return false;
    DWORD type = 0, size = 0;
    const LONG queried = RegQueryValueExW(h, L"NexusPCControl", nullptr, &type, nullptr, &size);
    RegCloseKey(h);
    return queried == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size >= sizeof(wchar_t);
}

bool SetAutostart(bool on) {
    HKEY h = nullptr;
    const LONG opened = RegCreateKeyExW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr);
    if (opened != ERROR_SUCCESS) {
        logger::Error(MOD, "could not open HKCU Run key");
        return false;
    }

    LONG result = ERROR_SUCCESS;
    if (on) {
        const auto cfg = config::StoreInstance().Snapshot();
        const std::wstring exe = GetExePath();
        if (exe.empty()) {
            RegCloseKey(h);
            logger::Error(MOD, "could not resolve executable path for autostart");
            return false;
        }
        std::wstring val = L"\"" + exe + L"\"";
        if (cfg.startHidden) val += L" /tray";
        result = RegSetValueExW(h, L"NexusPCControl", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(val.c_str()),
            static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
    } else {
        result = RegDeleteValueW(h, L"NexusPCControl");
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(h);
    if (result != ERROR_SUCCESS) {
        logger::Error(MOD, "failed to update autostart registry value");
        return false;
    }
    logger::Info(MOD, on ? "autostart enabled (HKCU Run)" : "autostart disabled");
    return true;
}

void MessageBoxInfo(void* hwnd, const std::wstring& title, const std::wstring& text, UINT flags) {
    MessageBoxW((HWND)hwnd, text.c_str(), title.c_str(), flags | MB_SETFOREGROUND);
}

// ---------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------

App& Instance() {
    static App a;
    return a;
}

App::App() : bot_(client_) {}

bool App::Init() {
    auto& store = config::StoreInstance();
    const bool configLoaded = store.Load();

    auto cfg = store.Snapshot();
    logger::Init(util::GetLogDir(), cfg.debugLog);
    logger::Info(MOD, "initializing (config dir resolved)");

    // Create a stable, random installation ID once. This is a label for future
    // multi-device routing, not a credential and not a replacement for pairing.
    cfg = store.Snapshot();
    if (cfg.deviceId.empty()) {
        GUID deviceGuid{};
        wchar_t guidText[40]{};
        if (CoCreateGuid(&deviceGuid) == S_OK && StringFromGUID2(deviceGuid, guidText, _countof(guidText)) > 0) {
            std::wstring compact;
            compact.reserve(32);
            for (wchar_t ch : std::wstring(guidText)) {
                if (ch == L'{' || ch == L'}' || ch == L'-') continue;
                compact.push_back(ch);
            }
            cfg.deviceId = "NXC-" + util::WideToUtf8(compact);
            if (store.Update(cfg)) {
                logger::Info(MOD, "persistent device identity created");
            } else {
                logger::Error(MOD, "could not persist device identity; /device will report it unavailable");
            }
        } else {
            logger::Error(MOD, "Windows could not generate a device identity GUID");
        }
    }
    if (!configLoaded)
        logger::Error(MOD, "configuration could not be loaded or secured; token and settings will not be trusted");

    sysmon::MonitorInstance().SetIntervals(cfg.monitorIntervalMs, cfg.internetCheckIntervalMs);
    sysmon::MonitorInstance().Start();

    // Pair request -> desktop approval dialog (marshalled to UI thread by window)
    bot_.onPairRequest = [](const bot::PairRequest& req) {
        ui::PostPairRequest(req);
    };

    // If a token is already configured, start the service
    if (store.HasToken()) {
        bot_.Start();
    }
    return true;
}

void App::Run() {
    logger::Info(MOD, "UI message loop started; thread=" + std::to_string(GetCurrentThreadId()));
    MSG msg{};
    for (;;) {
        const BOOL result = GetMessageW(&msg, nullptr, 0, 0);
        if (result > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        if (result == 0) {
            logger::Info(MOD, "UI message loop ended by WM_QUIT; code=" + std::to_string(msg.wParam));
        } else {
            logger::Error(MOD, "GetMessageW failed; Win32 error=" + std::to_string(GetLastError()));
        }
        break;
    }
}

void App::NotifySystemShutdown() {
    // WM_ENDSESSION with wParam=TRUE confirms Windows is ending the session.
    if (systemShutdownNotified_) return;
    systemShutdownNotified_ = true;
    // Use a separate short-lived WinHTTP client so shutdown does not wait for
    // the polling worker or background tasks to join.
    bot_.NotifySystemShutdown();
}

void App::Shutdown() {
    logger::Info(MOD, "shutting down");
    {
        std::lock_guard<std::mutex> lk(testThreadMutex_);
        if (testThread_.joinable()) testThread_.join();
    }
    bot_.Stop();
    client_.ForgetCredentials();
    sysmon::MonitorInstance().Stop();
    logger::Info(MOD, "shutdown completed; worker services stopped");
}

bool App::Connect(const std::wstring& token) {
    if (token.empty()) return false;
    if (!config::StoreInstance().SetToken(token)) {
        logger::Error(MOD, "failed to store token");
        return false;
    }
    logger::Info(MOD, "token saved, starting bot service");
    bot_.Restart();
    return true;
}

bool App::Disconnect() {
    logger::Info(MOD, "emergency disconnect requested from UI");
    bot_.Stop();
    client_.ForgetCredentials();
    // Clear stored token so nothing reconnects until the user acts again.
    auto cfg = config::StoreInstance().Snapshot();
    cfg.tokenEnc.clear();
    if (!config::StoreInstance().Update(cfg)) {
        logger::Error(MOD, "disconnect stopped the bot, but encrypted token removal could not be persisted");
        return false;
    }
    return true;
}

void App::TestConnectionAsync() {
    std::lock_guard<std::mutex> lk(testThreadMutex_);
    if (testRunning_.load()) return;
    if (testThread_.joinable()) testThread_.join();
    testRunning_ = true;
    try {
        testThread_ = std::thread([this]() {
            struct RunningReset {
                std::atomic<bool>& flag;
                ~RunningReset() { flag.store(false); }
            } reset{testRunning_};

            try {
                auto cfg = config::StoreInstance().Snapshot();
                std::wstring token;
                if (!config::StoreInstance().GetToken(token)) {
                    ui::PostTestResult(false, L"Токен не задан. Введите токен и подключитесь.");
                    return;
                }
                tg::Client tmp;
                tmp.Configure(cfg.apiBase.empty() ? L"https://api.telegram.org" : cfg.apiBase,
                              std::move(token), cfg.testMode);
                if (!tmp.Open()) {
                    ui::PostTestResult(false, L"Не удалось открыть безопасное соединение с Telegram API.");
                    return;
                }
                auto r = tmp.GetMe();
                if (!r.transportOk) {
                    ui::PostTestResult(false, L"Сеть недоступна или сервер не отвечает.");
                } else if (r.status == 401 || r.status == 404) {
                    ui::PostTestResult(false, L"Токен отклонён Telegram (HTTP 401/404). Проверьте токен.");
                } else if (!r.ApiOk()) {
                    ui::PostTestResult(false, util::Fmt(L"Ошибка Telegram API (HTTP %ld)", r.status));
                } else {
                    auto id = tg::ParseGetMe(r.body);
                    if (id.valid) {
                        ui::PostTestResult(true,
                            util::Fmt(L"Подключение успешно: @%s", util::Utf8ToWide(id.username).c_str()));
                    } else {
                        ui::PostTestResult(false, L"Некорректный ответ сервера.");
                    }
                }
                tmp.Close();
            } catch (const std::exception& e) {
                logger::Error(MOD, std::string("Telegram connection test failed: ") + e.what());
                ui::PostTestResult(false, L"Внутренняя ошибка при проверке соединения.");
            } catch (...) {
                logger::Error(MOD, "Telegram connection test failed with an unknown exception");
                ui::PostTestResult(false, L"Неизвестная ошибка при проверке соединения.");
            }
        });
    } catch (const std::exception& e) {
        testRunning_ = false;
        logger::Error(MOD, std::string("could not start Telegram connection-test thread: ") + e.what());
        ui::PostTestResult(false, L"Не удалось запустить фоновую проверку соединения.");
    } catch (...) {
        testRunning_ = false;
        logger::Error(MOD, "could not start Telegram connection-test thread");
        ui::PostTestResult(false, L"Не удалось запустить фоновую проверку соединения.");
    }
}

} // namespace app
