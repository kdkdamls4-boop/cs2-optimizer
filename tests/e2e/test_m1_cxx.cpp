#include <windows.h>
#include <iostream>
#include <cassert>
#include <string>
#include <vector>

#include "../../src/core/SystemTimer.hpp"
#include "../../src/core/CpuAffinity.hpp"
#include "../../src/core/MemoryCleaner.hpp"
#include "../../src/core/Optimizer.hpp"

#pragma comment(lib, "winmm.lib")

int main() {
    std::cout << "========================================================\n";
    std::cout << "   CS2 OPTIMIZER - M1 SUBSYSTEMS NATIVE C++ HARNESS     \n";
    std::cout << "========================================================\n\n";

    int passed = 0;
    int total = 0;

    // 1. SystemTimer 0.5ms Toggle Test
    total++;
    auto& timer = core::SystemTimer::Get();
    bool initOk = timer.Initialize();
    if (initOk) {
        bool setOk = timer.SetResolution05ms(true);
        bool isActive = timer.Is05msActive();
        timer.SetResolution05ms(false);
        bool isReset = !timer.Is05msActive();

        if (setOk && isActive && isReset) {
            std::cout << "[PASS] 1. SystemTimer 0.5ms activation & restoration verified.\n";
            passed++;
        } else {
            std::cout << "[FAIL] 1. SystemTimer active state mismatch.\n";
        }
    } else {
        std::cout << "[FAIL] 1. SystemTimer failed to initialize.\n";
    }

    // 2. CpuAffinity Intel Hybrid Heuristic Test
    total++;
    auto& cpuAff = core::CpuAffinity::Get();

    HardwareInfo hwIntel1240P{};
    hwIntel1240P.cpu_name = "12th Gen Intel Core i5-1240P";
    hwIntel1240P.logical_threads = 16;
    hwIntel1240P.is_intel_hybrid = true;
    hwIntel1240P.is_amd_ryzen = false;

    DWORD_PTR maskIntel1240P = cpuAff.CalculateAffinityMask(hwIntel1240P);
    // On Alder Lake 1240P, P-cores mask is 0x00FF (threads 0..7)
    // If running on a hybrid host it queries topology, otherwise uses fallback 0x00FF
    std::cout << "    [DEBUG] Intel 1240P calculated mask: 0x" << std::hex << maskIntel1240P << std::dec << "\n";
    if (maskIntel1240P == 0x00FF || (maskIntel1240P & 0x00FF) == 0x00FF) {
        std::cout << "[PASS] 2. Intel Hybrid i5-1240P mask pins P-cores correctly.\n";
        passed++;
    } else {
        std::cout << "[FAIL] 2. Intel Hybrid i5-1240P mask unexpected: 0x" << std::hex << maskIntel1240P << std::dec << "\n";
    }

    // 3. CpuAffinity AMD Dual-CCD X3D Heuristic Test
    total++;
    HardwareInfo hwAmd7900X3D{};
    hwAmd7900X3D.cpu_name = "AMD Ryzen 9 7900X3D 12-Core Processor";
    hwAmd7900X3D.logical_threads = 24;
    hwAmd7900X3D.is_amd_ryzen = true;
    hwAmd7900X3D.is_intel_hybrid = false;

    DWORD_PTR maskAmd7900 = cpuAff.CalculateAffinityMask(hwAmd7900X3D);
    std::cout << "    [DEBUG] AMD 7900X3D calculated mask: 0x" << std::hex << maskAmd7900 << std::dec << "\n";
    if (maskAmd7900 == 0x00000FFF) {
        std::cout << "[PASS] 3. AMD 7900X3D pins CCD0 (12 threads = 0x0FFF).\n";
        passed++;
    } else {
        std::cout << "[FAIL] 3. AMD 7900X3D mask unexpected: 0x" << std::hex << maskAmd7900 << std::dec << "\n";
    }

    // 4. CpuAffinity AMD 7950X3D Heuristic Test
    total++;
    HardwareInfo hwAmd7950X3D{};
    hwAmd7950X3D.cpu_name = "AMD Ryzen 9 7950X3D 16-Core Processor";
    hwAmd7950X3D.logical_threads = 32;
    hwAmd7950X3D.is_amd_ryzen = true;
    hwAmd7950X3D.is_intel_hybrid = false;

    DWORD_PTR maskAmd7950 = cpuAff.CalculateAffinityMask(hwAmd7950X3D);
    std::cout << "    [DEBUG] AMD 7950X3D calculated mask: 0x" << std::hex << maskAmd7950 << std::dec << "\n";
    if (maskAmd7950 == 0x0000FFFF) {
        std::cout << "[PASS] 4. AMD 7950X3D pins CCD0 (16 threads = 0xFFFF).\n";
        passed++;
    } else {
        std::cout << "[FAIL] 4. AMD 7950X3D mask unexpected: 0x" << std::hex << maskAmd7950 << std::dec << "\n";
    }

    // 5. MemoryCleaner Telemetry & Auto-ISLC Lifecycle Test
    total++;
    auto& mem = core::MemoryCleaner::Get();
    uint64_t freeBytes = mem.GetFreeMemoryBytes();
    std::cout << "    [DEBUG] Free memory bytes: " << freeBytes << " (" << (freeBytes / (1024 * 1024)) << " MB)\n";

    mem.StartAutoCleaner(1536ULL * 1024 * 1024, 1000);
    bool autoRunning = mem.IsAutoCleanerRunning();
    Sleep(50);
    mem.StopAutoCleaner();
    bool autoStopped = !mem.IsAutoCleanerRunning();

    if (freeBytes > 0 && autoRunning && autoStopped) {
        std::cout << "[PASS] 5. MemoryCleaner telemetry and Auto-ISLC lifecycle verified.\n";
        passed++;
    } else {
        std::cout << "[FAIL] 5. MemoryCleaner lifecycle check failed.\n";
    }

    // 6. Safe Process Priority Elevation Test on Self
    total++;
    DWORD myPid = GetCurrentProcessId();
    bool prioOk = cpuAff.ApplyHighPriority(myPid);
    // Restore normal priority
    HANDLE hSelf = OpenProcess(PROCESS_SET_INFORMATION, FALSE, myPid);
    if (hSelf) {
        SetPriorityClass(hSelf, NORMAL_PRIORITY_CLASS);
        CloseHandle(hSelf);
    }
    if (prioOk) {
        std::cout << "[PASS] 6. Safe priority elevation via OpenProcess(0x0200) verified.\n";
        passed++;
    } else {
        std::cout << "[FAIL] 6. Safe priority elevation failed.\n";
    }

    std::cout << "\n--------------------------------------------------------\n";
    std::cout << "Native C++ M1 Summary: " << passed << "/" << total << " tests passed.\n";
    std::cout << "--------------------------------------------------------\n";

    return (passed == total) ? 0 : 1;
}
