// Nexus PC Control - system monitoring (CPU, RAM, uptime, internet, agent health)
#pragma once
#include <cstdint>
#include <atomic>
#include <string>
#include <functional>
#include <mutex>
#include <thread>
#include <condition_variable>

namespace sysmon {

enum class NetState { Unknown, Online, Offline };
enum class TgState { Unknown, Online, Offline };

struct Snapshot {
    double cpuPercent = 0;          // 0..100
    double ramPercent = 0;          // 0..100
    uint64_t ramUsedBytes = 0;
    uint64_t ramTotalBytes = 0;
    uint64_t uptimeSec = 0;
    NetState net = NetState::Unknown;
    TgState tg = TgState::Unknown;
    uint64_t lastPollOkTick = 0;    // GetTickCount64() of last successful getUpdates
    bool agentHealthy = false;      // polling thread alive and responding
};

class Monitor {
public:
    // Starts the sampling thread using the persisted CPU/RAM and network intervals.
    void Start();
    void Stop();
    void SetIntervals(uint32_t monitorIntervalMs, uint32_t internetCheckIntervalMs);

    // Thread-safe snapshot read
    Snapshot Get() const;

    // Telegram connectivity is reported by the bot thread
    void SetTelegramOnline(bool online);
    void SetLastPollOk(uint64_t tick);

    // Called from the UI at shutdown
    void RequestInternetCheckNow();

private:
    void ThreadProc();
    void SampleCpuRam();
    void CheckInternet();

    std::atomic<bool> running_{false};
    std::atomic<bool> internetProbeNow_{false};
    std::atomic<uint32_t> monitorIntervalMs_{1000};
    std::atomic<uint32_t> internetCheckIntervalMs_{30000};
    // CPU sampling state
    uint64_t prevIdle_ = 0, prevKernel_ = 0, prevUser_ = 0;
    uint32_t cpus_ = 1;
    int netFailures_ = 0;   // guarded by snapMutex_

    // Snapshot storage and worker lifecycle are explicitly synchronized.
    mutable std::mutex snapMutex_;
    std::mutex lifecycleMutex_;
    std::mutex waitMutex_;
    std::condition_variable waitCv_;
    std::thread thread_;
    Snapshot snap_;

    std::atomic<bool> tgOnline_{false};
    std::atomic<uint64_t> lastPollOk_{0};
};

// Global monitor instance
Monitor& MonitorInstance();

} // namespace sysmon
