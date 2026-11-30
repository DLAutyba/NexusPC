// Nexus PC Control - power operations implementation
#include "syspower.h"
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <algorithm>
#include <cstdint>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")

namespace syspower {

static const char* MOD = "power";
// Track only a shutdown/restart request successfully scheduled by this app.
// A deadline prevents stale state from authorizing a later unrelated cancel.
static std::atomic<uint64_t> g_shutdownDeadlineTick{0};

static bool EnableShutdownPrivilege() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok))
        return false;
    TOKEN_PRIVILEGES tp{};
    LUID luid{};
    if (!LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &luid)) {
        CloseHandle(tok);
        return false;
    }
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    BOOL ok = AdjustTokenPrivileges(tok, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    DWORD err = GetLastError();
    CloseHandle(tok);
    return ok && err == ERROR_SUCCESS;
}

ActionResult LockWorkstation() {
    ActionResult res;
    logger::Info(MOD, "LockWorkStation requested");
    if (::LockWorkStation()) {
        res.ok = true;
        logger::Info(MOD, "workstation locked");
    } else {
        res.error = L"Не удалось заблокировать компьютер (ошибка " + util::Fmt(L"%lu", GetLastError()) + L")";
        logger::ErrorW(MOD, res.error);
    }
    return res;
}

ActionResult InitiateShutdown(int countdownSec, bool reboot) {
    ActionResult res;
    logger::Info(MOD, std::string(reboot ? "restart" : "shutdown") +
              " requested, countdown=" + std::to_string(countdownSec) + "s");
    if (!EnableShutdownPrivilege()) {
        logger::Warn(MOD, "SE_SHUTDOWN privilege not enabled (trying anyway)");
    }
    std::wstring msg = reboot
        ? L"Nexus PC Control: перезагрузка запрошена через Telegram. Отменить: /cancel"
        : L"Nexus PC Control: выключение запрошено через Telegram. Отменить: /cancel";
    if (InitiateSystemShutdownW(nullptr, (LPWSTR)msg.c_str(), (DWORD)countdownSec,
                                FALSE /* forceAppsClosed */, (BOOL)reboot)) {
        res.ok = true;
        const uint64_t safeCountdown = static_cast<uint64_t>(std::max(0, countdownSec));
        g_shutdownDeadlineTick = GetTickCount64() + (safeCountdown + 5ULL) * 1000ULL;
        logger::Info(MOD, reboot ? "restart initiated" : "shutdown initiated");
    } else {
        res.error = L"Не удалось инициировать выключение (ошибка " + util::Fmt(L"%lu", GetLastError()) + L")";
        logger::ErrorW(MOD, res.error);
    }
    return res;
}

ActionResult AbortShutdown() {
    ActionResult res;
    logger::Info(MOD, "abort shutdown requested");
    if (!IsShutdownPending()) {
        res.error = L"Нет активного выключения/перезагрузки, запущенного Nexus PC Control";
        return res;
    }
    if (!EnableShutdownPrivilege()) {
        logger::Warn(MOD, "SE_SHUTDOWN privilege not enabled for abort (trying anyway)");
    }
    if (AbortSystemShutdownW(nullptr)) {
        res.ok = true;
        logger::Info(MOD, "shutdown aborted");
    } else {
        res.error = L"Не удалось отменить выключение (ошибка " + util::Fmt(L"%lu", GetLastError()) + L")";
        logger::ErrorW(MOD, res.error);
    }
    // Clear our ownership marker whether Windows accepted the cancel or the
    // operation had already been cancelled/expired by another actor.
    g_shutdownDeadlineTick = 0;
    return res;
}

bool IsShutdownPending() {
    uint64_t deadline = g_shutdownDeadlineTick.load();
    if (deadline == 0) return false;
    if (GetTickCount64() < deadline) return true;
    g_shutdownDeadlineTick.compare_exchange_strong(deadline, 0);
    return false;
}

} // namespace syspower
