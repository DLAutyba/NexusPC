// Nexus PC Control - configuration storage implementation
#include "config.h"
#include "json.h"
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <shellapi.h>
#include <thread>
#include <algorithm>

namespace config {

static const char* MOD = "config";

// ---------------------------------------------------------------------------
// DPAPI helpers
// ---------------------------------------------------------------------------

// App-specific entropy: constant, per-application (not per-user secret).
static const wchar_t kEntropy[] = L"NexusPCControl.TokenEntropy.v1";

static bool DpapiProtect(const std::string& plain, std::vector<uint8_t>& blob) {
    DATA_BLOB in{}, out{};
    std::wstring entW = kEntropy;
    std::string ent = util::WideToUtf8(entW);
    in.pbData = (BYTE*)plain.data();
    in.cbData = (DWORD)plain.size();
    out.pbData = nullptr;
    out.cbData = 0;
    DATA_BLOB entBlob{};
    entBlob.pbData = (BYTE*)ent.data();
    entBlob.cbData = (DWORD)ent.size();
    if (!CryptProtectData(&in, L"NexusPCControl token", &entBlob, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out))
        return false;
    blob.assign(out.pbData, out.pbData + out.cbData);
    LocalFree(out.pbData);
    return true;
}

static bool DpapiUnprotect(const std::vector<uint8_t>& blob, std::string& plain) {
    DATA_BLOB in{}, out{};
    std::string ent = util::WideToUtf8(kEntropy);
    DATA_BLOB entBlob{};
    entBlob.pbData = (BYTE*)ent.data();
    entBlob.cbData = (DWORD)ent.size();
    in.pbData = (BYTE*)blob.data();
    in.cbData = (DWORD)blob.size();
    if (!CryptUnprotectData(&in, nullptr, &entBlob, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &out))
        return false;
    plain.assign((char*)out.pbData, out.cbData);
    if (out.pbData && out.cbData) SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

// ---------------------------------------------------------------------------
// Store
// ---------------------------------------------------------------------------

std::wstring Store::FilePath() const {
    return util::GetConfigDir() + L"\\config.json";
}

bool Store::Load() {
    std::lock_guard<std::mutex> lk(m_);
    Config defaults;
    configWriteBlocked_ = false;
    if (!util::EnsurePrivateConfigDir()) {
        logger::Error(MOD, "config directory ACL could not be restricted to the current user and SYSTEM");
        cfg_ = defaults;
        return false;
    }
    const std::wstring filePath = FilePath();
    const DWORD fileAttributes = GetFileAttributesW(filePath.c_str());
    if (fileAttributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            cfg_ = defaults;
            return true; // genuine first run
        }
        logger::Error(MOD, "existing config could not be inspected; refusing to treat it as first-run defaults");
        configWriteBlocked_ = true;
        cfg_ = defaults;
        return false;
    }
    if ((fileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        logger::Error(MOD, "config path points to a directory, not a file");
        configWriteBlocked_ = true;
        cfg_ = defaults;
        return false;
    }

    std::string text;
    if (!util::ReadFileText(filePath, text)) {
        logger::Error(MOD, "existing config could not be read; refusing to overwrite it with defaults");
        configWriteBlocked_ = true;
        cfg_ = defaults;
        return false;
    }
    try {
        json::Value root = json::Value::Parse(text);
        cfg_ = defaults;
        cfg_.apiBase = util::Utf8ToWide(root.GetString("apiBase", "https://api.telegram.org"));
        if (cfg_.apiBase.empty()) cfg_.apiBase = L"https://api.telegram.org";
        cfg_.tokenEnc = root.GetString("tokenEnc", "");
        cfg_.authorizedUserId = root.GetInt("authorizedUserId", 0);
        cfg_.authorizedUserName = util::Utf8ToWide(root.GetString("authorizedUserName", ""));
        cfg_.deviceId = root.GetString("deviceId", "");
        cfg_.autostart = root.GetBool("autostart", false);
        cfg_.startHidden = root.GetBool("startHidden", false);
        cfg_.closeToTray = root.GetBool("closeToTray", true);
        cfg_.showTrayIcon = root.GetBool("showTrayIcon", true);
        if (!cfg_.showTrayIcon) {
            // Do not load an unreachable invisible-background configuration.
            cfg_.startHidden = false;
            cfg_.closeToTray = false;
        }
        cfg_.firstRunDone = root.GetBool("firstRunDone", false);
        const int64_t requestedCountdown = root.GetInt("shutdownCountdownSec", 30);
        cfg_.shutdownCountdownSec = static_cast<int>(std::clamp<int64_t>(requestedCountdown, 5, 600));
#ifdef NEXUS_ENABLE_TEST_CLI
        cfg_.testMode = root.GetBool("testMode", false);
#else
        cfg_.testMode = false; // production builds never accept test mode from disk
#endif
        cfg_.debugLog = root.GetBool("debugLog", false);
        cfg_.resourceAlertsEnabled = root.GetBool("resourceAlertsEnabled", false);
        cfg_.lifecycleNotificationsEnabled = root.GetBool("lifecycleNotificationsEnabled", false);
        const int64_t requestedTheme = root.GetInt("uiTheme", 0);
        cfg_.uiTheme = (requestedTheme >= 0 && requestedTheme <= 2)
            ? static_cast<int>(requestedTheme) : 0;
        const int64_t requestedMonitorInterval = root.GetInt("monitorIntervalMs", 1000);
        cfg_.monitorIntervalMs = (requestedMonitorInterval == 2000 || requestedMonitorInterval == 5000)
            ? static_cast<int>(requestedMonitorInterval) : 1000;
        const int64_t requestedInternetInterval = root.GetInt("internetCheckIntervalMs", 30000);
        cfg_.internetCheckIntervalMs = (requestedInternetInterval == 15000 || requestedInternetInterval == 60000)
            ? static_cast<int>(requestedInternetInterval) : 30000;
        if (auto* wol = root.Find("wol")) {
            cfg_.wol.mac = util::Utf8ToWide(wol->GetString("mac", ""));
            cfg_.wol.broadcast = util::Utf8ToWide(wol->GetString("broadcast", "255.255.255.255"));
            const int64_t requestedPort = wol->GetInt("port", 9);
            cfg_.wol.port = (requestedPort >= 1 && requestedPort <= 65535)
                ? static_cast<uint16_t>(requestedPort) : static_cast<uint16_t>(9);
        }
        return true;
    } catch (const std::exception& e) {
        logger::Error(MOD, std::string("config parse failed: ") + e.what() + " - preserving the damaged file");
        const std::wstring backupPath = filePath + L".corrupt." +
            std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64());
        if (!MoveFileExW(filePath.c_str(), backupPath.c_str(), MOVEFILE_WRITE_THROUGH)) {
            logger::Error(MOD, "could not preserve corrupt config as a backup; settings writes will be blocked");
            configWriteBlocked_ = true;
        } else {
            logger::Warn(MOD, "corrupt configuration preserved at a .corrupt backup path; defaults loaded");
            configWriteBlocked_ = false;
        }
        cfg_ = defaults;
        return false;
    }
}

bool Store::Save() const {
    std::lock_guard<std::mutex> lk(m_);
    return SaveLocked();
}

bool Store::SaveLocked() const {
    if (configWriteBlocked_) {
        logger::Error(MOD, "refusing to overwrite an unpreserved corrupt configuration file");
        return false;
    }
    if (!util::EnsurePrivateConfigDir()) {
        logger::Error(MOD, "refusing to write config: private config directory ACL could not be applied");
        return false;
    }
    json::Value root = json::Value::MakeObj();
    root.Set("apiBase", json::Value::MakeStr(util::WideToUtf8(cfg_.apiBase)));
    root.Set("tokenEnc", json::Value::MakeStr(cfg_.tokenEnc));
    root.Set("authorizedUserId", json::Value::MakeInt(cfg_.authorizedUserId));
    root.Set("authorizedUserName", json::Value::MakeStr(util::WideToUtf8(cfg_.authorizedUserName)));
    root.Set("deviceId", json::Value::MakeStr(cfg_.deviceId));
    root.Set("autostart", json::Value::MakeBool(cfg_.autostart));
    root.Set("startHidden", json::Value::MakeBool(cfg_.startHidden));
    root.Set("closeToTray", json::Value::MakeBool(cfg_.closeToTray));
    root.Set("showTrayIcon", json::Value::MakeBool(cfg_.showTrayIcon));
    root.Set("firstRunDone", json::Value::MakeBool(cfg_.firstRunDone));
    root.Set("shutdownCountdownSec", json::Value::MakeInt(cfg_.shutdownCountdownSec));
#ifdef NEXUS_ENABLE_TEST_CLI
    root.Set("testMode", json::Value::MakeBool(cfg_.testMode));
#endif
    root.Set("debugLog", json::Value::MakeBool(cfg_.debugLog));
    root.Set("resourceAlertsEnabled", json::Value::MakeBool(cfg_.resourceAlertsEnabled));
    root.Set("lifecycleNotificationsEnabled", json::Value::MakeBool(cfg_.lifecycleNotificationsEnabled));
    root.Set("uiTheme", json::Value::MakeInt(std::clamp(cfg_.uiTheme, 0, 2)));
    root.Set("monitorIntervalMs", json::Value::MakeInt(cfg_.monitorIntervalMs));
    root.Set("internetCheckIntervalMs", json::Value::MakeInt(cfg_.internetCheckIntervalMs));
    json::Value wol = json::Value::MakeObj();
    wol.Set("mac", json::Value::MakeStr(util::WideToUtf8(cfg_.wol.mac)));
    wol.Set("broadcast", json::Value::MakeStr(util::WideToUtf8(cfg_.wol.broadcast)));
    wol.Set("port", json::Value::MakeInt(cfg_.wol.port));
    root.Set("wol", std::move(wol));

    if (!util::WriteFileTextAtomic(FilePath(), root.Dump())) {
        logger::ErrorW(MOD, L"failed to write config file");
        return false;
    }
    return true;
}

Config Store::Snapshot() const {
    std::lock_guard<std::mutex> lk(m_);
    return cfg_;
}

bool Store::Update(const Config& c) {
    std::lock_guard<std::mutex> lk(m_);
    Config previous = cfg_;
    cfg_ = c;
    if (!cfg_.showTrayIcon) {
        cfg_.startHidden = false;
        cfg_.closeToTray = false;
    }
    if (!SaveLocked()) {
        cfg_ = std::move(previous);
        logger::Error(MOD, "configuration update rolled back because persistence failed");
        return false;
    }
    return true;
}

bool Store::SetToken(const std::wstring& token) {
    if (token.empty()) return false;
    std::string plain = util::WideToUtf8(token);
    std::vector<uint8_t> blob;
    const bool protectedOk = DpapiProtect(plain, blob);
    if (!plain.empty()) SecureZeroMemory(plain.data(), plain.size());
    if (!protectedOk) {
        logger::Error(MOD, "DPAPI protect failed");
        return false;
    }
    std::lock_guard<std::mutex> lk(m_);
    const std::string previous = cfg_.tokenEnc;
    cfg_.tokenEnc = util::Base64Encode(blob);
    if (!SaveLocked()) {
        cfg_.tokenEnc = previous;
        logger::Error(MOD, "token was encrypted but config persistence failed");
        return false;
    }
    logger::Info(MOD, "bot token stored (DPAPI-encrypted)");
    return true;
}

bool Store::GetToken(std::wstring& out) const {
    std::string enc;
    {
        std::lock_guard<std::mutex> lk(m_);
        enc = cfg_.tokenEnc;
    }
    if (enc.empty()) return false;
    std::vector<uint8_t> blob;
    if (!util::Base64Decode(enc, blob)) return false;
    std::string plain;
    if (!DpapiUnprotect(blob, plain)) {
        logger::Error(MOD, "DPAPI unprotect failed (config was probably created by another user)");
        return false;
    }
    out = util::Utf8ToWide(plain);
    if (!plain.empty()) SecureZeroMemory(plain.data(), plain.size());
    return !out.empty();
}

bool Store::HasToken() const {
    std::lock_guard<std::mutex> lk(m_);
    return !cfg_.tokenEnc.empty();
}

Store& StoreInstance() {
    static Store s;
    return s;
}

} // namespace config
