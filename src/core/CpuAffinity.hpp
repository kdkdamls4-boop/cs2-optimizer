#pragma once

#include <windows.h>
#include <string>
#include <cstdint>

struct HardwareInfo;

namespace core {

class CpuAffinity {
public:
    static CpuAffinity& Get();

    // R3: Safe process priority elevation via OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid)
    bool ApplyHighPriority(DWORD pid);

    // R3: Pin process to optimal cores (P-cores on Intel Hybrid, CCD0 on AMD dual-CCD X3D)
    bool ApplyOptimalAffinity(DWORD pid, const HardwareInfo& hw);

    // R3: Topology-based affinity mask calculation
    DWORD_PTR CalculateAffinityMask(const HardwareInfo& hw);

    // Architecture queries
    bool IsIntelHybrid() const;
    bool IsAmdDualCcdX3D() const;

    // Helper & status methods
    bool ApplyOptimizationToProcess(DWORD pid, const HardwareInfo& hw, std::string& statusMsg);
    bool RestoreDefaultAffinity(DWORD pid, std::string& statusMsg);
    DWORD_PTR GetLastAppliedMask() const;

private:
    CpuAffinity();
    ~CpuAffinity() = default;

    CpuAffinity(const CpuAffinity&) = delete;
    CpuAffinity& operator=(const CpuAffinity&) = delete;

    DWORD_PTR QueryIntelHybridPCoreMask() const;
    DWORD_PTR QueryAmdDualCcd0Mask(const HardwareInfo& hw) const;
    DWORD_PTR GetFullSystemAffinityMask() const;

    DWORD_PTR m_lastAppliedMask = 0;
};

} // namespace core
