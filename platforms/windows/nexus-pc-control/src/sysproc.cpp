// Nexus PC Control - process enumeration implementation (Toolhelp32)
#include "sysproc.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <algorithm>
#include <unordered_map>
#include <cstdint>

#pragma comment(lib, "psapi.lib")

namespace sysproc {

static bool GetProcStats(uint32_t pid, uint64_t& cpuTime100ns, uint64_t& ramBytes) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    FILETIME create, exit, kernel, user;
    if (GetProcessTimes(h, &create, &exit, &kernel, &user)) {
        cpuTime100ns = ((uint64_t)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime) +
                       ((uint64_t)user.dwHighDateTime << 32 | user.dwLowDateTime);
    }
    PROCESS_MEMORY_COUNTERS pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(h, &pmc, sizeof(pmc))) {
        ramBytes = pmc.WorkingSetSize;
    }
    CloseHandle(h);
    return true;
}

std::vector<ProcInfo> Enumerate() {
    std::vector<ProcInfo> out;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0) continue; // System Idle Process
            ProcInfo pi;
            pi.pid = pe.th32ProcessID;
            pi.name = pe.szExeFile;
            uint64_t cpu = 0, ram = 0;
            GetProcStats(pi.pid, cpu, ram);
            pi.ramMb = (double)ram / (1024.0 * 1024.0);
            out.push_back(std::move(pi));
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return out;
}

std::vector<ProcInfo> SampleWithCpu(uint32_t sampleMs, size_t topN) {
    sampleMs = std::max<uint32_t>(sampleMs, 1);
    auto first = Enumerate();

    struct CpuSample {
        uint64_t cpuTime100ns = 0;
        uint64_t creationTime100ns = 0;
    };
    auto toU64 = [](const FILETIME& ft) -> uint64_t {
        return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) |
               static_cast<uint64_t>(ft.dwLowDateTime);
    };
    auto readSample = [&](uint32_t pid, CpuSample& sample) -> bool {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) return false;
        FILETIME created{}, exited{}, kernel{}, user{};
        const BOOL ok = GetProcessTimes(h, &created, &exited, &kernel, &user);
        CloseHandle(h);
        if (!ok) return false;
        sample.creationTime100ns = toU64(created);
        sample.cpuTime100ns = toU64(kernel) + toU64(user);
        return true;
    };

    // Do not create a baseline for processes whose initial sample failed.
    std::unordered_map<uint32_t, CpuSample> time0;
    time0.reserve(first.size());
    for (const auto& p : first) {
        CpuSample sample{};
        if (readSample(p.pid, sample)) time0.emplace(p.pid, sample);
    }

    Sleep(sampleMs);
    auto second = Enumerate();

    const double processorCount = static_cast<double>(std::max(1u, util::NumProcessors()));
    const double divisor = static_cast<double>(sampleMs) * 10000.0 * processorCount;

    for (auto& p : second) {
        auto it = time0.find(p.pid);
        if (it == time0.end()) continue;
        CpuSample current{};
        if (!readSample(p.pid, current)) continue;
        // A PID may have been recycled during the sampling interval.
        if (current.creationTime100ns != it->second.creationTime100ns ||
            current.cpuTime100ns < it->second.cpuTime100ns) continue;

        const uint64_t delta = current.cpuTime100ns - it->second.cpuTime100ns;
        double pct = 100.0 * static_cast<double>(delta) / divisor;
        if (pct < 0.0) pct = 0.0;
        if (pct > 100.0) pct = 100.0;
        p.cpuPercent = pct;
    }

    std::sort(second.begin(), second.end(), [](const ProcInfo& a, const ProcInfo& b) {
        if (a.cpuPercent != b.cpuPercent) return a.cpuPercent > b.cpuPercent;
        return a.ramMb > b.ramMb;
    });
    if (second.size() > topN) second.resize(topN);
    return second;
}

} // namespace sysproc
