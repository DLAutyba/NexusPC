#include "system_info.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string_view>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <unistd.h>
#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <net/if.h>

namespace nexus {
namespace {

struct CpuTicks { std::uint64_t idle = 0; std::uint64_t total = 0; };

CpuTicks ReadCpuTicks() {
    std::ifstream in("/proc/stat");
    std::string label;
    CpuTicks out;
    std::uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
    if (in >> label >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal) {
        out.idle = idle + iowait;
        out.total = user + nice + system + idle + iowait + irq + softirq + steal;
    }
    return out;
}

std::pair<std::uint64_t, std::uint64_t> ReadMemory() {
    std::ifstream in("/proc/meminfo");
    std::string key, unit;
    std::uint64_t value = 0, total = 0, available = 0;
    while (in >> key >> value >> unit) {
        if (key == "MemTotal:") total = value * 1024;
        else if (key == "MemAvailable:") available = value * 1024;
        if (total != 0 && available != 0) break;
    }
    if (total == 0) return {0, 0};
    if (available > total) available = total;
    return {total - available, total};
}

std::string ReadOsName() {
    std::ifstream in("/etc/os-release");
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("PRETTY_NAME=", 0) == 0) {
            std::string value = line.substr(12);
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            return value;
        }
    }
    return "Linux";
}

struct RawProcess {
    int pid = 0;
    std::string name;
    std::uint64_t ticks = 0;
    std::uint64_t startTimeTicks = 0;
    std::uint64_t rssPages = 0;
};

bool ReadOneProcess(int pid, RawProcess& out) {
    const std::string path = "/proc/" + std::to_string(pid) + "/stat";
    std::ifstream in(path);
    std::string line;
    if (!std::getline(in, line)) return false;
    const auto open = line.find('(');
    const auto close = line.rfind(')');
    if (open == std::string::npos || close == std::string::npos ||
        close <= open || close + 2 >= line.size()) return false;

    out.pid = pid;
    out.name = line.substr(open + 1, close - open - 1);
    std::istringstream rest(line.substr(close + 2));
    std::string field;
    std::uint64_t userTicks = 0, systemTicks = 0;
    long long rss = 0;

    // The remaining stream starts at proc stat field 3 (state). Extract only
    // fields 14, 15, 22 and 24 instead of allocating a vector for every field.
    for (int fieldNumber = 3; fieldNumber <= 24; ++fieldNumber) {
        if (!(rest >> field)) return false;
        try {
            switch (fieldNumber) {
                case 14: userTicks = std::stoull(field); break;
                case 15: systemTicks = std::stoull(field); break;
                case 22: out.startTimeTicks = std::stoull(field); break;
                case 24: rss = std::stoll(field); break;
                default: break;
            }
        } catch (...) {
            return false;
        }
    }
    out.ticks = userTicks + systemTicks;
    out.rssPages = rss > 0 ? static_cast<std::uint64_t>(rss) : 0;
    return true;
}

std::vector<RawProcess> ReadRawProcesses() {
    std::vector<RawProcess> out;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator("/proc", ec)) {
        if (ec) break;
        const std::string name = entry.path().filename().string();
        if (name.empty() || !std::all_of(name.begin(), name.end(), [](unsigned char c) { return c >= '0' && c <= '9'; })) continue;
        try {
            const int pid = std::stoi(name);
            RawProcess p;
            if (ReadOneProcess(pid, p)) out.push_back(std::move(p));
        } catch (...) {}
    }
    return out;
}

} // namespace

SystemSnapshot ReadSystemSnapshot() {
    SystemSnapshot snap;
    static std::mutex cpuMutex;
    static CpuTicks previous{};
    static bool initialized = false;
    std::lock_guard<std::mutex> cpuLock(cpuMutex);
    const CpuTicks current = ReadCpuTicks();
    if (!initialized) {
        // The first sample only establishes a baseline. Do not sleep on the GUI
        // thread just to manufacture an initial CPU percentage.
        previous = current;
        initialized = true;
    } else {
        if (current.total > previous.total) {
            const auto totalDelta = current.total - previous.total;
            const auto idleDelta = current.idle >= previous.idle ? current.idle - previous.idle : 0;
            snap.cpuPercent = 100.0 * static_cast<double>(totalDelta - std::min(totalDelta, idleDelta)) /
                              static_cast<double>(totalDelta);
        }
        previous = current;
    }

    const auto [used, total] = ReadMemory();
    snap.ramUsedBytes = used;
    snap.ramTotalBytes = total;
    snap.ramPercent = total ? 100.0 * static_cast<double>(used) / static_cast<double>(total) : 0.0;

    std::ifstream uptime("/proc/uptime");
    double up = 0.0;
    if (uptime >> up && up >= 0.0) snap.uptimeSeconds = static_cast<std::uint64_t>(up);

    std::ifstream load("/proc/loadavg");
    load >> snap.load1 >> snap.load5 >> snap.load15;

    std::array<char, 256> host{};
    if (::gethostname(host.data(), host.size() - 1) == 0) snap.hostname = host.data();
    snap.osName = ReadOsName();
    const long cpus = ::sysconf(_SC_NPROCESSORS_ONLN);
    snap.cpuThreads = cpus > 0 ? static_cast<unsigned int>(cpus) : 1U;

    struct statvfs fs{};
    if (::statvfs("/", &fs) == 0) {
        const std::uint64_t block = static_cast<std::uint64_t>(fs.f_frsize);
        snap.diskTotalBytes = static_cast<std::uint64_t>(fs.f_blocks) * block;
        snap.diskFreeBytes = static_cast<std::uint64_t>(fs.f_bavail) * block;
    }
    return snap;
}

std::vector<ProcessInfo> ReadTopProcesses(std::size_t limit) {
    const auto first = ReadRawProcesses();
    std::this_thread::sleep_for(std::chrono::milliseconds(900));
    const auto second = ReadRawProcesses();

    // PID-index the baseline once. The previous nested linear search made the
    // comparison O(N^2) on systems with many short-lived processes.
    std::unordered_map<int, RawProcess> previousByPid;
    previousByPid.reserve(first.size());
    for (const auto& process : first)
        previousByPid.emplace(process.pid, process);

    std::vector<ProcessInfo> out;
    out.reserve(second.size());
    const long ticksPerSecond = ::sysconf(_SC_CLK_TCK);
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    for (const auto& now : second) {
        const auto prev = previousByPid.find(now.pid);
        double cpu = 0.0;
        if (prev != previousByPid.end() && now.startTimeTicks == prev->second.startTimeTicks &&
            now.ticks >= prev->second.ticks && ticksPerSecond > 0) {
            cpu = static_cast<double>(now.ticks - prev->second.ticks) /
                  static_cast<double>(ticksPerSecond) / 0.9 * 100.0;
        }
        const double ram = static_cast<double>(now.rssPages) *
                           static_cast<double>(pageSize > 0 ? pageSize : 4096) /
                           (1024.0 * 1024.0);
        out.push_back({now.pid, now.name, cpu, ram});
    }
    std::sort(out.begin(), out.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
        return a.cpuPercent > b.cpuPercent;
    });
    if (out.size() > limit) out.resize(limit);
    return out;
}


std::uint64_t ReadProcessRssBytes(int pid) {
    if (pid <= 0) return 0;
    std::ifstream in("/proc/" + std::to_string(pid) + "/statm");
    std::uint64_t totalPages = 0;
    std::uint64_t residentPages = 0;
    if (!(in >> totalPages >> residentPages)) return 0;
    (void)totalPages;
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    const std::uint64_t pageBytes = pageSize > 0
        ? static_cast<std::uint64_t>(pageSize) : 4096ULL;
    if (residentPages > std::numeric_limits<std::uint64_t>::max() / pageBytes) return 0;
    return residentPages * pageBytes;
}

std::uint64_t ReadCurrentProcessRssBytes() {
    return ReadProcessRssBytes(static_cast<int>(::getpid()));
}

std::string FormatBytes(std::uint64_t bytes) {
    static constexpr std::array<const char*, 5> units{"B", "KiB", "MiB", "GiB", "TiB"};
    double n = static_cast<double>(bytes);
    std::size_t i = 0;
    while (n >= 1024.0 && i + 1 < units.size()) { n /= 1024.0; ++i; }
    std::ostringstream s;
    s << std::fixed << std::setprecision(i == 0 ? 0 : 1) << n << ' ' << units[i];
    return s.str();
}

std::string FormatUptime(std::uint64_t seconds) {
    const auto days = seconds / 86400;
    const auto hours = (seconds / 3600) % 24;
    const auto minutes = (seconds / 60) % 60;
    std::ostringstream out;
    if (days) out << days << " дн. ";
    out << hours << " ч. " << minutes << " мин.";
    return out.str();
}

std::string ReadDiskSummary() {
    struct statvfs fs{};
    if (::statvfs("/", &fs) != 0) return "Не удалось прочитать свободное место корневого раздела.";
    const std::uint64_t block = static_cast<std::uint64_t>(fs.f_frsize);
    const auto total = static_cast<std::uint64_t>(fs.f_blocks) * block;
    const auto free = static_cast<std::uint64_t>(fs.f_bavail) * block;
    return "Корневой раздел (/): " + FormatBytes(free) + " свободно из " + FormatBytes(total);
}

std::string ReadNetworkSummary() {
    ifaddrs* interfaces = nullptr;
    if (::getifaddrs(&interfaces) != 0) return "Не удалось прочитать сетевые интерфейсы.";
    std::ostringstream out;
    out << "Сетевые интерфейсы (IPv4)\n";
    std::size_t count = 0;
    for (const ifaddrs* item = interfaces; item; item = item->ifa_next) {
        if (!item->ifa_addr || item->ifa_addr->sa_family != AF_INET) continue;
        if ((item->ifa_flags & IFF_UP) == 0 || (item->ifa_flags & IFF_LOOPBACK) != 0) continue;
        const auto* address = reinterpret_cast<const sockaddr_in*>(item->ifa_addr);
        char buffer[INET_ADDRSTRLEN]{};
        if (!::inet_ntop(AF_INET, &address->sin_addr, buffer, sizeof(buffer))) continue;
        out << "• " << item->ifa_name << ": " << buffer << '\n';
        ++count;
    }
    ::freeifaddrs(interfaces);
    if (count == 0) out << "Активных интерфейсов IPv4 не найдено.\n";
    out << "\nПоказаны только локальные адреса; внешний IP не запрашивался.";
    return out.str();
}

std::string ReadDeviceSummary() {
    const auto s = ReadSystemSnapshot();
    std::ostringstream out;
    out << "Устройство: " << s.hostname << '\n'
        << "ОС: " << s.osName << '\n'
        << "Потоки ЦП: " << s.cpuThreads << '\n'
        << "Нагрузка (1/5/15 мин): " << std::fixed << std::setprecision(2)
        << s.load1 << " / " << s.load5 << " / " << s.load15;
    return out.str();
}

std::string ReadProcessesSummary() {
    const auto processes = ReadTopProcesses(12);
    std::ostringstream out;
    out << "Топ процессов по ЦП\n";
    out << "PID     CPU%    RAM      Имя\n";
    for (const auto& p : processes) {
        out << std::setw(6) << p.pid << "  " << std::setw(6) << std::fixed << std::setprecision(1)
            << p.cpuPercent << "  " << std::setw(7) << std::setprecision(0) << p.ramMiB
            << " MiB  " << p.name << '\n';
    }
    return out.str();
}

} // namespace nexus
