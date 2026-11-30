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
#include <sstream>
#include <string_view>
#include <thread>
#include <mutex>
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
    const auto close = line.rfind(')');
    if (close == std::string::npos || close + 2 >= line.size()) return false;
    out.pid = pid;
    out.name = line.substr(line.find('(') + 1, close - line.find('(') - 1);
    std::istringstream rest(line.substr(close + 2));
    std::vector<std::string> fields;
    std::string field;
    while (rest >> field) fields.push_back(field);
    // fields start at proc stat field 3 (state); utime/stime are 14/15,
    // starttime is 22 and RSS is 24.
    if (fields.size() <= 21) return false;
    try {
        out.ticks = std::stoull(fields[11]) + std::stoull(fields[12]);
        out.startTimeTicks = std::stoull(fields[19]);
        const long long rss = std::stoll(fields[21]);
        out.rssPages = rss > 0 ? static_cast<std::uint64_t>(rss) : 0;
    } catch (...) { return false; }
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
    if (!initialized) {
        previous = ReadCpuTicks();
        initialized = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    const CpuTicks current = ReadCpuTicks();
    if (current.total > previous.total) {
        const auto totalDelta = current.total - previous.total;
        const auto idleDelta = current.idle >= previous.idle ? current.idle - previous.idle : 0;
        snap.cpuPercent = 100.0 * static_cast<double>(totalDelta - std::min(totalDelta, idleDelta)) /
                          static_cast<double>(totalDelta);
    }
    previous = current;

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
    std::vector<ProcessInfo> out;
    const long ticksPerSecond = ::sysconf(_SC_CLK_TCK);
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    for (const auto& now : second) {
        const auto prev = std::find_if(first.begin(), first.end(), [&](const RawProcess& p) { return p.pid == now.pid; });
        double cpu = 0.0;
        if (prev != first.end() && now.startTimeTicks == prev->startTimeTicks &&
            now.ticks >= prev->ticks && ticksPerSecond > 0)
            cpu = static_cast<double>(now.ticks - prev->ticks) / static_cast<double>(ticksPerSecond) / 0.9 * 100.0;
        const double ram = static_cast<double>(now.rssPages) * static_cast<double>(pageSize > 0 ? pageSize : 4096) / (1024.0 * 1024.0);
        out.push_back({now.pid, now.name, cpu, ram});
    }
    std::sort(out.begin(), out.end(), [](const ProcessInfo& a, const ProcessInfo& b) { return a.cpuPercent > b.cpuPercent; });
    if (out.size() > limit) out.resize(limit);
    return out;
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
