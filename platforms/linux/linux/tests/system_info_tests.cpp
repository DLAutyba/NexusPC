#include "system_info.h"

#include <cmath>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {
bool check(bool condition, const char* message) {
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    return condition;
}
}

int main() {
    bool ok = true;
    const auto snapshot = nexus::ReadSystemSnapshot();
    ok &= check(snapshot.cpuThreads >= 1, "at least one logical CPU is reported");
    ok &= check(std::isfinite(snapshot.cpuPercent) && snapshot.cpuPercent >= 0.0 && snapshot.cpuPercent <= 100.0,
                "CPU percentage is finite and bounded");
    ok &= check(std::isfinite(snapshot.ramPercent) && snapshot.ramPercent >= 0.0 && snapshot.ramPercent <= 100.0,
                "RAM percentage is finite and bounded");
    ok &= check(snapshot.ramUsedBytes <= snapshot.ramTotalBytes, "used RAM does not exceed total RAM");
    ok &= check(snapshot.diskFreeBytes <= snapshot.diskTotalBytes, "available root disk does not exceed total capacity");
    ok &= check(nexus::ReadCurrentProcessRssBytes() > 0, "current process RSS is measurable from /proc/self/statm");
    ok &= check(nexus::ReadProcessRssBytes(static_cast<int>(::getpid())) > 0,
                "arbitrary live process RSS is measurable by PID");
    ok &= check(nexus::ReadProcessRssBytes(0) == 0,
                "invalid PID is rejected without reading process memory");
    ok &= check(std::isfinite(snapshot.load1) && std::isfinite(snapshot.load5) && std::isfinite(snapshot.load15),
                "load averages are finite");
    ok &= check(nexus::FormatBytes(1024) == "1.0 KiB", "byte formatter uses binary units");
    ok &= check(nexus::FormatUptime(90061) == "1 дн. 1 ч. 1 мин.", "uptime formatter handles day boundaries");
    const std::string network = nexus::ReadNetworkSummary();
    ok &= check(!network.empty(), "local network summary returns a diagnostic string");
    ok &= check(network.find("внешний IP не запрашивался") != std::string::npos,
                "network summary explicitly avoids external-IP lookup");
    if (!ok) return 1;
    std::cout << "PASS: system snapshot bounds, formatters and local network summary.\n";
    return 0;
}
