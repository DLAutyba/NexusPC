// Nexus PC Control - logger implementation
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <atomic>
#include <algorithm>

namespace logger {

namespace {
    std::mutex g_mutex;
    std::wstring g_dir;
    std::atomic<bool> g_debug{false};
    static constexpr size_t kMaxLogSize = 1024 * 1024; // 1 MB per file

    const char* LevelName(Level l) {
        switch (l) {
            case Level::Debug: return "DEBUG";
            case Level::Info:  return "INFO ";
            case Level::Warn:  return "WARN ";
            case Level::Error: return "ERROR";
        }
        return "?";
    }

}

void Init(const std::wstring& logDir, bool debugEnabled) {
    std::lock_guard<std::mutex> lk(g_mutex);
    g_dir.clear();
    g_debug = debugEnabled;
    if (logDir.empty() || !util::EnsureDir(logDir)) return;
    g_dir = logDir;
    HANDLE h = CreateFileW((logDir + L"\\app.log").c_str(),
                           FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char line[160];
        const int n = std::snprintf(line, sizeof(line),
            "---- %04u-%02u-%02u %02u:%02u:%02u session start (debug=%s) ----\r\n",
            static_cast<unsigned>(st.wYear), static_cast<unsigned>(st.wMonth),
            static_cast<unsigned>(st.wDay), static_cast<unsigned>(st.wHour),
            static_cast<unsigned>(st.wMinute), static_cast<unsigned>(st.wSecond),
            debugEnabled ? "on" : "off");
        DWORD wr = 0;
        if (n > 0) WriteFile(h, line, static_cast<DWORD>(std::min(n, static_cast<int>(sizeof(line) - 1))), &wr, nullptr);
        // rotation: if file already too large, start a new one
        LARGE_INTEGER sz{};
        if (GetFileSizeEx(h, &sz) && sz.QuadPart > (LONGLONG)kMaxLogSize) {
            CloseHandle(h);
            DeleteFileW((logDir + L"\\app.2.log").c_str());
            MoveFileW((logDir + L"\\app.log").c_str(), (logDir + L"\\app.2.log").c_str());
        } else {
            CloseHandle(h);
        }
    }
}

void SetDebugEnabled(bool on) { g_debug = on; }
bool DebugEnabled() { return g_debug; }

void Write(Level level, const char* module, const std::string& message) {
    if (level == Level::Debug && !g_debug) return;
    std::lock_guard<std::mutex> lk(g_mutex);
    if (g_dir.empty()) return;

    std::wstring path = g_dir + L"\\app.log";

    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;

    // Rotate whenever the active file has crossed the size limit. The old
    // one-shot latch could miss a later threshold crossing during a long run.
    LARGE_INTEGER currentSize{};
    if (GetFileSizeEx(h, &currentSize) && currentSize.QuadPart > static_cast<LONGLONG>(kMaxLogSize)) {
        CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
        const std::wstring backupPath = g_dir + L"\\app.2.log";
        (void)DeleteFileW(backupPath.c_str());
        if (!MoveFileExW(path.c_str(), backupPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            // Keep the existing log if the backup move is blocked.
        }
        h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[1024 * 4];
    const int n = std::snprintf(line, sizeof(line),
        "%02u:%02u:%02u.%03u %s [%s] %s\r\n",
        static_cast<unsigned>(st.wHour), static_cast<unsigned>(st.wMinute),
        static_cast<unsigned>(st.wSecond), static_cast<unsigned>(st.wMilliseconds),
        LevelName(level), module ? module : "unknown", message.c_str());
    DWORD wr = 0;
    if (n > 0) WriteFile(h, line, static_cast<DWORD>(std::min(n, static_cast<int>(sizeof(line) - 1))), &wr, nullptr);
    CloseHandle(h);
}

void Debug(const char* m, const std::string& msg) { Write(Level::Debug, m, msg); }
void Info(const char* m, const std::string& msg)  { Write(Level::Info, m, msg); }
void Warn(const char* m, const std::string& msg)  { Write(Level::Warn, m, msg); }
void Error(const char* m, const std::string& msg) { Write(Level::Error, m, msg); }

void InfoW(const char* m, const std::wstring& msg)  { Write(Level::Info, m, util::WideToUtf8(msg)); }
void WarnW(const char* m, const std::wstring& msg)  { Write(Level::Warn, m, util::WideToUtf8(msg)); }
void ErrorW(const char* m, const std::wstring& msg) { Write(Level::Error, m, util::WideToUtf8(msg)); }
void DebugW(const char* m, const std::wstring& msg) { Write(Level::Debug, m, util::WideToUtf8(msg)); }

} // namespace logger
