// Nexus PC Control - entry point
#include "app.h"
#include "ui/window.h"
#include "config.h"
#include "log.h"
#include "util.h"
#include "screenshot.h"
#include "json.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <exception>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <cstdint>
#include <cstring>

// Parses "--name=value" / "--name value" style args
#ifdef NEXUS_ENABLE_TEST_CLI
static bool GetArgValue(const wchar_t* name, std::wstring& out) {
    int nArgs = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &nArgs);
    if (!args) return false;
    bool found = false;
    std::wstring want = std::wstring(L"--") + name + L"=";
    for (int i = 0; i < nArgs; i++) {
        std::wstring a = args[i];
        if (a.rfind(want, 0) == 0) {
            out = a.substr(want.size());
            found = true;
            break;
        }
        // also "--name value" form
        std::wstring bare = std::wstring(L"--") + name;
        if (a == bare && i + 1 < nArgs) {
            out = args[i + 1];
            found = true;
            break;
        }
    }
    LocalFree(args);
    return found;
}
#endif

static bool HasFlag(const wchar_t* name) {
    int nArgs = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &nArgs);
    if (!args) return false;
    bool found = false;
    std::wstring want = std::wstring(L"--") + name;
    std::wstring slash = std::wstring(L"/") + name;
    for (int i = 0; i < nArgs; i++) {
        std::wstring a = args[i];
        if (a == want || a == slash) { found = true; break; }
    }
    LocalFree(args);
    return found;
}


static std::wstring g_crashLogPath;

static void WriteCrashDiagnostic(const char* line) noexcept {
    OutputDebugStringA(line);
    OutputDebugStringA("\r\n");
    if (g_crashLogPath.empty()) return;
    HANDLE file = CreateFileW(g_crashLogPath.c_str(), FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, line, static_cast<DWORD>(std::strlen(line)), &written, nullptr);
    static constexpr char newline[] = "\r\n";
    WriteFile(file, newline, 2, &written, nullptr);
    CloseHandle(file);
}

static LONG WINAPI NexusUnhandledExceptionFilter(EXCEPTION_POINTERS* info) {
    DWORD code = 0;
    void* address = nullptr;
    if (info && info->ExceptionRecord) {
        code = info->ExceptionRecord->ExceptionCode;
        address = info->ExceptionRecord->ExceptionAddress;
    }
    char line[256]{};
    std::snprintf(line, sizeof(line),
        "unhandled SEH exception code=0x%08lX address=%p thread=%lu",
        static_cast<unsigned long>(code), address,
        static_cast<unsigned long>(GetCurrentThreadId()));
    WriteCrashDiagnostic(line);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void InstallCrashDiagnostics() {
    const std::wstring logDir = util::GetLogDir();
    // logger::Init normally creates this directory, but crash logging is installed
    // before App::Init, so create it explicitly for failures during startup.
    if (!logDir.empty() && util::EnsureDir(logDir))
        g_crashLogPath = logDir + L"\\crash.log";
    SetUnhandledExceptionFilter(&NexusUnhandledExceptionFilter);
    std::set_terminate([]() {
        char line[160]{};
        std::snprintf(line, sizeof(line),
            "std::terminate invoked thread=%lu",
            static_cast<unsigned long>(GetCurrentThreadId()));
        WriteCrashDiagnostic(line);
        std::abort();
    });
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    (void)nCmdShow;

    // Single instance: if another copy is running, bring its window to front
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"NexusPCControl_SingleInstance");
    if (!mutex) {
        MessageBoxW(nullptr, L"Не удалось создать системный mutex для защиты от второго экземпляра.",
                    L"Nexus PC Control", MB_OK | MB_ICONERROR);
        return 2;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND prev = FindWindowW(L"NexusPCControlMainWindow", nullptr);
        if (prev) {
            ShowWindow(prev, SW_RESTORE);
            SetForegroundWindow(prev);
        }
        CloseHandle(mutex);
        return 0;
    }
    struct MutexGuard {
        HANDLE handle;
        ~MutexGuard() { if (handle) { ReleaseMutex(handle); CloseHandle(handle); } }
    } mutexGuard{mutex};

    // Install crash diagnostics before App::Init starts monitor/Telegram workers.
    InstallCrashDiagnostics();

#ifdef NEXUS_ENABLE_TEST_CLI
    // Test-only hooks. This block is excluded from all normal/release builds:
    // command-line arguments can be inspected by other local processes.
    if (HasFlag(L"self-test-json-parser")) {
        try {
            const auto valid = json::Value::Parse(R"({"ok":true,"n":-12.5e+2,"s":"A\uD83D\uDE00"})");
            if (!valid.GetBool("ok") || valid.Find("n") == nullptr ||
                valid.Find("n")->num != -1250.0 || valid.Find("s") == nullptr ||
                valid.Find("s")->str.size() != 5) return 42;
            const std::string malformed[] = {
                "", "{", "[1,]", "{\"x\":1} trailing", "01", "+1", "1.", "1e",
                "NaN", "Infinity", "\"\\uD800\"", "\"\\uDC00\"",
                "{\"x\":1,\"x\":2}", std::string("\"a") + char(1) + "b\""
            };
            for (const auto& text : malformed) {
                bool rejected = false;
                try { (void)json::Value::Parse(text); }
                catch (const std::exception&) { rejected = true; }
                if (!rejected) return 43;
            }
            return 0;
        } catch (const std::exception&) {
            return 44;
        }
    }
    if (HasFlag(L"exit-after-setup")) {
        std::wstring token;
        if (GetArgValue(L"token", token)) {
            config::StoreInstance().Load();
            const bool saved = config::StoreInstance().SetToken(token);
            if (!token.empty()) SecureZeroMemory(token.data(), token.size() * sizeof(wchar_t));
            return saved ? 0 : 2;
        }
        return 3;
    }
    if (HasFlag(L"verify-token-storage")) {
        config::StoreInstance().Load();
        std::wstring token;
        const bool restored = config::StoreInstance().GetToken(token);
        if (!token.empty()) SecureZeroMemory(token.data(), token.size() * sizeof(wchar_t));
        return restored ? 0 : 4;
    }
    if (HasFlag(L"self-test-screenshot-encoder")) {
        std::wstring details;
        const bool ok = screenshot::RunEncoderSelfTest(details);
        if (!details.empty()) logger::InfoW("test", details);
        return ok ? 0 : 5;
    }
#endif

    bool startHidden = HasFlag(L"tray");

    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(comHr) && comHr != RPC_E_CHANGED_MODE) {
        MessageBoxW(nullptr, L"Не удалось инициализировать COM.", L"Nexus PC Control", MB_OK | MB_ICONERROR);
        return 3;
    }
    struct ComGuard { bool owned; ~ComGuard() { if (owned) CoUninitialize(); } } comGuard{SUCCEEDED(comHr)};

    {
        app::App& a = app::Instance();
        if (!a.Init()) {
            MessageBoxW(nullptr, L"Ошибка инициализации приложения.", L"Nexus PC Control",
                        MB_OK | MB_ICONERROR);
            return 1;
        }
        logger::Info("crash", "unhandled exception diagnostics installed; crash.log is enabled");

        if (!ui::CreateMainWindowInternal(hInst)) {
            MessageBoxW(nullptr, L"Не удалось создать окно приложения (Direct2D?).",
                        L"Nexus PC Control", MB_OK | MB_ICONERROR);
            a.Shutdown();
            return 1;
        }
        ui::CreateMainWindow(startHidden);

        a.Run();
        a.Shutdown();
    }

    return 0;
}
