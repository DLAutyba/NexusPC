// Nexus PC Control - application glue: service wiring, autostart, helpers
#pragma once
#include "config.h"
#include "tgapi.h"
#include "bot.h"
#include "sysmon.h"
#include <string>
#include <thread>
#include <mutex>
#include <atomic>

namespace app {

// Registry-backed autostart (HKCU\...\Run). This is the standard, visible,
// user-controllable mechanism (no service, no hidden persistence).
bool IsAutostartEnabled();
bool SetAutostart(bool on);
std::wstring GetExePath();

// Shows a simple task-dialog-like MessageBox helper (thread: any)
void MessageBoxInfo(void* hwnd, const std::wstring& title, const std::wstring& text, UINT flags);

class App {
public:
    App();
    bool Init();                 // load config, init monitor, create window (via ui module)
    void Run();                  // message loop
    void Shutdown();             // stop bot, monitor
    void NotifySystemShutdown(); // best-effort notice after WM_ENDSESSION confirms session end

    config::Store& Cfg() { return config::StoreInstance(); }
    bot::Bot& BotRef() { return bot_; }
    sysmon::Monitor& Mon() { return sysmon::MonitorInstance(); }

    // Telegram service control from UI
    bool Connect(const std::wstring& token);   // stores token (DPAPI), restarts bot
    bool Disconnect();                          // emergency disconnect
    void TestConnectionAsync();                 // validates token, posts result to UI

private:
    tg::Client client_;
    bot::Bot bot_;
    std::thread testThread_;
    std::mutex testThreadMutex_;
    std::atomic<bool> testRunning_{false};
    bool systemShutdownNotified_ = false;
};

// Global app instance (single windowed app)
App& Instance();

} // namespace app
