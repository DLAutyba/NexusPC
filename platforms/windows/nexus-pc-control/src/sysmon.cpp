// Nexus PC Control - system monitoring implementation
#include "sysmon.h"
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <thread>
#include <exception>
#include <chrono>
#include <mutex>

#pragma comment(lib, "ws2_32.lib")


namespace sysmon {

static const char* MOD = "sysmon";

Monitor& MonitorInstance() {
    static Monitor m;
    return m;
}

void Monitor::Start() {
    std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
    if (running_.load()) return;
    // Join a worker that has finished before publishing the next running state.
    // Otherwise an old worker could set running_=false after the new worker starts.
    if (thread_.joinable()) {
        if (thread_.get_id() == std::this_thread::get_id()) return;
        thread_.join();
    }
    running_.store(true);
    cpus_ = util::NumProcessors();
    try {
        thread_ = std::thread([this]() {
            try {
                ThreadProc();
            } catch (const std::exception& e) {
                running_.store(false);
                logger::Error(MOD, std::string("unhandled monitor-worker exception: ") + e.what());
            } catch (...) {
                running_.store(false);
                logger::Error(MOD, "unhandled unknown monitor-worker exception");
            }
        });
    } catch (...) {
        running_.store(false);
        logger::Error(MOD, "failed to create monitor worker thread");
    }
}

void Monitor::Stop() {
    std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
    running_.store(false);
    waitCv_.notify_all();
    if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id())
        thread_.join();
}

void Monitor::SetTelegramOnline(bool online) { tgOnline_ = online; }
void Monitor::SetLastPollOk(uint64_t tick) { lastPollOk_ = tick; }
void Monitor::RequestInternetCheckNow() {
    // the probe loop checks this flag every 2s
    internetProbeNow_ = true;
}

Snapshot Monitor::Get() const {
    Snapshot s;
    {
        std::lock_guard<std::mutex> lk(snapMutex_);
        s = snap_;
    }
    s.tg = tgOnline_ ? TgState::Online : TgState::Offline;
    s.lastPollOkTick = lastPollOk_;
    uint64_t now = GetTickCount64();
    s.agentHealthy = running_ && s.lastPollOkTick != 0 && (now - s.lastPollOkTick) < 120000;
    return s;
}

void Monitor::SampleCpuRam() {
    FILETIME idle, kernel, user;
    if (GetSystemTimes(&idle, &kernel, &user)) {
        uint64_t idleT = ((uint64_t)idle.dwHighDateTime << 32) | idle.dwLowDateTime;
        uint64_t kernT = ((uint64_t)kernel.dwHighDateTime << 32) | kernel.dwLowDateTime;
        uint64_t userT = ((uint64_t)user.dwHighDateTime << 32) | user.dwLowDateTime;
        uint64_t dIdle = idleT - prevIdle_;
        uint64_t dKern = kernT - prevKernel_;
        uint64_t dUser = userT - prevUser_;
        if (prevKernel_ || prevUser_) {
            uint64_t total = dKern + dUser;
            if (total > 0) {
                double pct = 100.0 - (100.0 * (double)dIdle / (double)total);
                if (pct < 0) pct = 0;
                if (pct > 100) pct = 100;
                std::lock_guard<std::mutex> lk(snapMutex_);
                snap_.cpuPercent = pct;
            }
        }
        prevIdle_ = idleT; prevKernel_ = kernT; prevUser_ = userT;
    }
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        std::lock_guard<std::mutex> lk(snapMutex_);
        snap_.ramTotalBytes = ms.ullTotalPhys;
        snap_.ramUsedBytes = ms.ullTotalPhys - ms.ullAvailPhys;
        snap_.ramPercent = ms.dwMemoryLoad;
    }
    {
        std::lock_guard<std::mutex> lk(snapMutex_);
        snap_.uptimeSec = (uint64_t)(GetTickCount64() / 1000);
    }
}

void Monitor::CheckInternet() {
    // Test TCP reachability of Telegram's HTTPS endpoint instead of ICMP.
    // Many networks block ping while allowing normal HTTPS traffic.
    ADDRINFOA hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    ADDRINFOA* results = nullptr;
    const int resolved = getaddrinfo("api.telegram.org", "443", &hints, &results);

    bool online = false;
    if (resolved == 0 && results) {
        for (ADDRINFOA* entry = results; entry && !online; entry = entry->ai_next) {
            SOCKET sock = socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
            if (sock == INVALID_SOCKET) continue;

            u_long nonBlocking = 1;
            if (ioctlsocket(sock, FIONBIO, &nonBlocking) == 0) {
                int rc = connect(sock, entry->ai_addr, (int)entry->ai_addrlen);
                if (rc == 0) {
                    online = true;
                } else {
                    const int connectError = WSAGetLastError();
                    if (connectError == WSAEWOULDBLOCK || connectError == WSAEINPROGRESS ||
                        connectError == WSAEINVAL) {
                        fd_set writable;
                        FD_ZERO(&writable);
                        FD_SET(sock, &writable);
                        timeval timeout{1, 500000};
                        const int selected = select(0, nullptr, &writable, nullptr, &timeout);
                        if (selected > 0 && FD_ISSET(sock, &writable)) {
                            int socketError = 0;
                            int errorSize = sizeof(socketError);
                            if (getsockopt(sock, SOL_SOCKET, SO_ERROR,
                                           reinterpret_cast<char*>(&socketError), &errorSize) == 0 && socketError == 0)
                                online = true;
                        }
                    }
                }
            }
            closesocket(sock);
        }
        freeaddrinfo(results);
    }

    std::lock_guard<std::mutex> lk(snapMutex_);
    if (online) {
        netFailures_ = 0;
        snap_.net = NetState::Online;
    } else if (++netFailures_ >= 2) {
        snap_.net = NetState::Offline;
    }
}

void Monitor::ThreadProc() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        logger::Error(MOD, "WSAStartup failed");
        running_ = false;
        return;
    }
    struct WinsockGuard { ~WinsockGuard() { WSACleanup(); } } winsockGuard;
    logger::Info(MOD, "monitor thread started");

    // Prime CPU counters
    SampleCpuRam();

    uint64_t lastProbe = 0;
    while (running_) {
        {
            std::unique_lock<std::mutex> lk(waitMutex_);
            waitCv_.wait_for(lk, std::chrono::seconds(1), [this] { return !running_.load(); });
        }
        if (!running_) break;
        SampleCpuRam();
        uint64_t now = GetTickCount64();
        if (internetProbeNow_.exchange(false) || now - lastProbe >= 30000) {
            lastProbe = now;
            CheckInternet();
        }
    }
    running_ = false;
    logger::Info(MOD, "monitor thread stopped");
}

} // namespace sysmon
