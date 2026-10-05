#include "CpuAffinity.hpp"
#include "Optimizer.hpp"
#include <vector>
#include <algorithm>
#include <thread>

namespace core {

CpuAffinity& CpuAffinity::Get() {
    static CpuAffinity instance;
    return instance;
}

CpuAffinity::CpuAffinity() {
}

DWORD_PTR CpuAffinity::GetLastAppliedMask() const {
    return m_lastAppliedMask;
}

DWORD_PTR CpuAffinity::GetFullSystemAffinityMask() const {
    DWORD_PTR processAffinity = 0;
    DWORD_PTR systemAffinity = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &processAffinity, &systemAffinity) && systemAffinity != 0) {
        return systemAffinity;
    }

    unsigned int threads = std::thread::hardware_concurrency();
    if (threads == 0) threads = 8;
    if (threads >= sizeof(DWORD_PTR) * 8) {
        return static_cast<DWORD_PTR>(~0ULL);
    }
    return (static_cast<DWORD_PTR>(1ULL) << threads) - 1;
}

DWORD_PTR CpuAffinity::QueryIntelHybridPCoreMask() const {
    DWORD bufferSize = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bufferSize);
    if (bufferSize == 0) {
        return 0;
    }

    std::vector<uint8_t> buffer(bufferSize);
    auto pInfo = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, pInfo, &bufferSize)) {
        return 0;
    }

    BYTE maxEff = 0;
    BYTE minEff = 0xFF;
    uint8_t* ptr = buffer.data();
    while (ptr < buffer.data() + bufferSize) {
        auto entry = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
        if (entry->Relationship == RelationProcessorCore) {
            if (entry->Processor.EfficiencyClass > maxEff) {
                maxEff = entry->Processor.EfficiencyClass;
            }
            if (entry->Processor.EfficiencyClass < minEff) {
                minEff = entry->Processor.EfficiencyClass;
            }
        }
        ptr += entry->Size;
    }

    // Hybrid CPU confirmed when heterogeneous efficiency classes exist (P-cores > E-cores)
    if (maxEff > 0 && maxEff > minEff) {
        DWORD_PTR pCoreMask = 0;
        ptr = buffer.data();
        while (ptr < buffer.data() + bufferSize) {
            auto entry = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
            if (entry->Relationship == RelationProcessorCore && entry->Processor.EfficiencyClass == maxEff) {
                for (WORD g = 0; g < entry->Processor.GroupCount; ++g) {
                    pCoreMask |= entry->Processor.GroupMask[g].Mask;
                }
            }
            ptr += entry->Size;
        }
        return pCoreMask;
    }

    return 0;
}

DWORD_PTR CpuAffinity::QueryAmdDualCcd0Mask(const HardwareInfo& hw) const {
    std::string cpuLower = hw.cpu_name;
    std::transform(cpuLower.begin(), cpuLower.end(), cpuLower.begin(), ::tolower);

    bool isAmd = hw.is_amd_ryzen || (cpuLower.find("amd") != std::string::npos) || (cpuLower.find("ryzen") != std::string::npos);
    if (!isAmd) {
        return 0;
    }

    bool isX3D = (cpuLower.find("x3d") != std::string::npos);

    // 1. Check L3 cache domain topology via Win32 API
    DWORD bufferSize = 0;
    GetLogicalProcessorInformationEx(RelationCache, nullptr, &bufferSize);
    if (bufferSize > 0) {
        std::vector<uint8_t> buffer(bufferSize);
        auto pInfo = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data());
        if (GetLogicalProcessorInformationEx(RelationCache, pInfo, &bufferSize)) {
            int l3Count = 0;
            DWORD_PTR firstL3Mask = 0;
            uint8_t* ptr = buffer.data();
            while (ptr < buffer.data() + bufferSize) {
                auto entry = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(ptr);
                if (entry->Relationship == RelationCache && entry->Cache.Level == 3) {
                    if (l3Count == 0) {
                        firstL3Mask = entry->Cache.GroupMask.Mask;
                    }
                    l3Count++;
                }
                ptr += entry->Size;
            }

            // Dual-CCD Ryzen with asymmetric L3 cache (e.g. 7900X3D, 7950X3D)
            if (l3Count >= 2 && (isX3D || firstL3Mask != 0)) {
                return firstL3Mask;
            }
        }
    }

    // 2. CPU model heuristic fallback for dual-CCD Ryzen X3D processors
    if (isX3D) {
        if (cpuLower.find("7950") != std::string::npos || cpuLower.find("9950") != std::string::npos || cpuLower.find("5950") != std::string::npos) {
            // 16 cores / 32 threads: CCD0 = first 8 physical cores (16 threads)
            return static_cast<DWORD_PTR>(0x0000FFFFULL);
        }
        if (cpuLower.find("7900") != std::string::npos || cpuLower.find("9900") != std::string::npos || cpuLower.find("5900") != std::string::npos) {
            // 12 cores / 24 threads: CCD0 = first 6 physical cores (12 threads)
            return static_cast<DWORD_PTR>(0x00000FFFULL);
        }
    }

    // Single-CCD Ryzen X3D (7800X3D, 9800X3D, 5800X3D, 5700X3D) or standard homogeneous Ryzen
    return 0;
}

DWORD_PTR CpuAffinity::CalculateAffinityMask(const HardwareInfo& hw) {
    // 1. AMD Dual-CCD X3D pinning to CCD0
    DWORD_PTR amdCcd0Mask = QueryAmdDualCcd0Mask(hw);
    if (amdCcd0Mask != 0) {
        return amdCcd0Mask;
    }

    // 2. Intel Hybrid P-core topology mapping
    DWORD_PTR pCoreMask = QueryIntelHybridPCoreMask();
    if (pCoreMask != 0) {
        return pCoreMask;
    }

    // Fallback heuristic for Intel Hybrid if OS reporting lacked EfficiencyClass
    if (hw.is_intel_hybrid) {
        std::string cpuLower = hw.cpu_name;
        std::transform(cpuLower.begin(), cpuLower.end(), cpuLower.begin(), ::tolower);

        if (hw.logical_threads >= 24) {
            return static_cast<DWORD_PTR>(0x0000FFFFULL); // 8 P-cores (16 threads)
        } else if (hw.logical_threads >= 20) {
            return static_cast<DWORD_PTR>(0x0000FFFFULL); // 8 P-cores (16 threads)
        } else if (hw.logical_threads >= 16) {
            // Mobile i5 (e.g. i5-1240P with 4 P-cores / 8 threads + 8 E-cores)
            if (cpuLower.find("1240") != std::string::npos || cpuLower.find("1250") != std::string::npos ||
                cpuLower.find("1340") != std::string::npos || cpuLower.find("1350") != std::string::npos) {
                return static_cast<DWORD_PTR>(0x00FFULL); // 4 P-cores (8 threads)
            }
            return static_cast<DWORD_PTR>(0x0FFFULL); // 6 P-cores (12 threads)
        } else if (hw.logical_threads >= 12) {
            return static_cast<DWORD_PTR>(0x0FFFULL); // 6 P-cores (12 threads)
        }
    }

    // 3. Homogeneous processors default to full system affinity mask
    return GetFullSystemAffinityMask();
}

bool CpuAffinity::IsIntelHybrid() const {
    if (QueryIntelHybridPCoreMask() != 0) {
        return true;
    }
    return Optimizer::Get().GetHardwareInfo().is_intel_hybrid;
}

bool CpuAffinity::IsAmdDualCcdX3D() const {
    return (QueryAmdDualCcd0Mask(Optimizer::Get().GetHardwareInfo()) != 0);
}

bool CpuAffinity::ApplyHighPriority(DWORD pid) {
    if (pid == 0) {
        return false;
    }

    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!hProcess) {
        return false;
    }

    BOOL res = SetPriorityClass(hProcess, HIGH_PRIORITY_CLASS);
    CloseHandle(hProcess);
    return (res != FALSE);
}

bool CpuAffinity::ApplyOptimalAffinity(DWORD pid, const HardwareInfo& hw) {
    if (pid == 0) {
        return false;
    }

    DWORD_PTR mask = CalculateAffinityMask(hw);
    if (mask == 0) {
        return false;
    }

    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!hProcess) {
        return false;
    }

    BOOL res = SetProcessAffinityMask(hProcess, mask);
    CloseHandle(hProcess);

    if (res) {
        m_lastAppliedMask = mask;
        return true;
    }
    return false;
}

bool CpuAffinity::ApplyOptimizationToProcess(DWORD pid, const HardwareInfo& hw, std::string& statusMsg) {
    if (pid == 0) {
        statusMsg = "Процесс CS2 не обнаружен (PID = 0).";
        return false;
    }

    bool prioOk = ApplyHighPriority(pid);
    bool affOk = ApplyOptimalAffinity(pid, hw);

    if (prioOk && affOk) {
        statusMsg = "Применен высокий приоритет и оптимальная маска ядер (0x" +
                    std::to_string(m_lastAppliedMask) + ") для CS2!";
        return true;
    } else if (prioOk) {
        statusMsg = "Установлен высокий приоритет CS2 (аффинити не изменилась).";
        return true;
    }

    statusMsg = "Не удалось применить оптимизацию CPU (Faceit AC или права доступа).";
    return false;
}

bool CpuAffinity::RestoreDefaultAffinity(DWORD pid, std::string& statusMsg) {
    if (pid == 0) {
        statusMsg = "Процесс CS2 не обнаружен (PID = 0).";
        return false;
    }

    DWORD_PTR fullMask = GetFullSystemAffinityMask();
    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!hProcess) {
        statusMsg = "Не удалось открыть процесс CS2.";
        return false;
    }

    BOOL res = SetProcessAffinityMask(hProcess, fullMask);
    CloseHandle(hProcess);

    if (res) {
        m_lastAppliedMask = fullMask;
        statusMsg = "Аффинити CS2 сброшено на все доступные ядра процессора.";
        return true;
    }

    statusMsg = "Не удалось восстановить аффинити CS2.";
    return false;
}

} // namespace core
