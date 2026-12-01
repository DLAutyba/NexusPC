// Nexus PC Control - configuration storage.
// SECURITY: the bot token is stored ONLY as a Windows DPAPI-encrypted blob
// (CryptProtectData, user scope). Plaintext token never touches disk or logs.
#pragma once
#include <string>
#include <cstdint>
#include <mutex>

namespace config {

struct Wol {
    std::wstring mac;          // "AA-BB-CC-DD-EE-FF" (any common separator allowed on input)
    std::wstring broadcast;    // default "255.255.255.255"
    uint16_t port = 9;
};

struct Config {
    // Telegram
    std::wstring apiBase = L"https://api.telegram.org";  // test override only
    std::string tokenEnc;        // base64 DPAPI blob (empty = no token)
    int64_t authorizedUserId = 0;
    std::wstring authorizedUserName;   // display name of the paired user

    // Persistent identity for this installation (not a secret, never used as an auth token).
    // A future relay can use it to address this exact device without guessing its hostname.
    std::string deviceId;

    // Behaviour
    bool autostart = false;
    bool startHidden = false;    // explicitly launch without the dashboard
    bool closeToTray = true;     // closing the dashboard hides it instead of exiting
    bool showTrayIcon = true;    // expose the tray entry point
    bool firstRunDone = false;
    int shutdownCountdownSec = 30;
    bool testMode = false;       // TESTS ONLY: system actions are logged, not executed
    bool debugLog = false;
    bool resourceAlertsEnabled = false; // opt-in CPU/RAM threshold notifications
    bool lifecycleNotificationsEnabled = false; // notify the paired user on OS startup/shutdown
    int uiTheme = 0;            // 0=blue dark, 1=black dark, 2=light
    int monitorIntervalMs = 1000;          // 1000, 2000, or 5000
    int internetCheckIntervalMs = 30000;   // 15000, 30000, or 60000

    // Wake-on-LAN
    Wol wol;
};

// Thread-safe config holder
class Store {
public:
    // Load from disk (or defaults only when the file is genuinely absent).
    // A corrupt file is preserved as a .corrupt backup before defaults are used.
    bool Load();
    bool Save() const;

    Config Snapshot() const;
    bool Update(const Config& c);

    // Token handling (DPAPI). SetToken stores encrypted blob; GetToken
    // decrypts on demand into memory only.
    bool SetToken(const std::wstring& token);
    bool GetToken(std::wstring& out) const;
    bool HasToken() const;

    std::wstring FilePath() const;

private:
    // SaveLocked: caller must hold m_. Public Save() wraps it with the lock.
    // (std::mutex is non-recursive; Update/SetToken call SaveLocked under lock.)
    bool SaveLocked() const;

    mutable std::mutex m_;
    Config cfg_;
    bool configWriteBlocked_ = false; // protects an existing corrupt config if backup creation failed
};

// Global store access (simple singleton wiring)
Store& StoreInstance();

} // namespace config
