// Nexus PC Control - running process enumeration
#pragma once
#include <vector>
#include <string>
#include <cstdint>

namespace sysproc {

struct ProcInfo {
    uint32_t pid = 0;
    std::wstring name;
    double cpuPercent = 0;   // sampled over interval
    double ramMb = 0;        // working set
};

// One pass enumeration (CPU = 0, RAM filled)
std::vector<ProcInfo> Enumerate();

// Two-pass enumeration with cpu sampling (waits sampleMs between passes).
// Returns top `topN` processes sorted by CPU desc.
std::vector<ProcInfo> SampleWithCpu(uint32_t sampleMs, size_t topN);

} // namespace sysproc
