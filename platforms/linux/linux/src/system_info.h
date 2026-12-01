#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nexus {

struct SystemSnapshot {
    double cpuPercent = 0.0;
    double ramPercent = 0.0;
    std::uint64_t ramUsedBytes = 0;
    std::uint64_t ramTotalBytes = 0;
    std::uint64_t uptimeSeconds = 0;
    double load1 = 0.0;
    double load5 = 0.0;
    double load15 = 0.0;
    std::string hostname;
    std::string osName;
    unsigned int cpuThreads = 1;
    std::uint64_t diskTotalBytes = 0;
    std::uint64_t diskFreeBytes = 0;
};

struct ProcessInfo {
    int pid = 0;
    std::string name;
    double cpuPercent = 0.0;
    double ramMiB = 0.0;
};

SystemSnapshot ReadSystemSnapshot();
std::vector<ProcessInfo> ReadTopProcesses(std::size_t limit = 10);
std::uint64_t ReadCurrentProcessRssBytes();
std::uint64_t ReadProcessRssBytes(int pid);
std::string FormatBytes(std::uint64_t bytes);
std::string FormatUptime(std::uint64_t seconds);
std::string ReadDiskSummary();
std::string ReadNetworkSummary();
std::string ReadDeviceSummary();
std::string ReadProcessesSummary();

} // namespace nexus
