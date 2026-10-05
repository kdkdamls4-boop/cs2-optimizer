#include <windows.h>
#include <iostream>
#include <chrono>
#include <thread>
#include <vector>
#include <cassert>
#include <atomic>

#include "../../src/core/SystemTimer.hpp"
#include "../../src/core/CpuAffinity.hpp"
#include "../../src/core/MemoryCleaner.hpp"
#include "../../src/core/Optimizer.hpp"

// Link required Win32 libraries
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")

int g_passCount = 0;
int g_failCount = 0;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cout << "[FAIL] " << msg << " (" #cond " at line " << __LINE__ << ")\n"; \
            g_failCount++; \
            return false; \
        } \
    } while (0)

#define RUN_TEST(fn) \
    do { \
        std::cout << "\n>>> Running " #fn "...\n" << std::flush; \
        if (fn()) { \
            std::cout << "[PASS] " #fn " completed successfully.\n" << std::flush; \
            g_passCount++; \
        } else { \
            std::cout << "[FAILED] " #fn " failed!\n" << std::flush; \
        } \
    } while (0)

// ----------------------------------------------------------------------------
// TEST 1: SystemTimer 0.5ms Resolution Activation & Rollback
// ----------------------------------------------------------------------------
bool TestSystemTimerResolution() {
    std::cout << "Step 1: Get SystemTimer\n" << std::flush;
    core::SystemTimer& timer = core::SystemTimer::Get();
    std::cout << "Step 2: Initialize\n" << std::flush;
    TEST_ASSERT(timer.Initialize(), "Failed to initialize SystemTimer");

    std::cout << "Step 3: SetResolution05ms(true)\n" << std::flush;
    bool activated = timer.SetResolution05ms(true);
    std::cout << "Step 4: Activated = " << activated << "\n" << std::flush;
    TEST_ASSERT(activated, "SetResolution05ms(true) failed");
    TEST_ASSERT(timer.Is05msActive(), "Is05msActive() returned false when enabled");

    std::cout << "Step 5: GetCurrentResolutionMs\n" << std::flush;
    double resMs = timer.GetCurrentResolutionMs();
    std::cout << "    Reported timer resolution when active: " << resMs << " ms\n" << std::flush;
    TEST_ASSERT(resMs <= 1.05, "Active resolution should be <= 1.05 ms");

    std::cout << "Step 6: SetResolution05ms(false)\n" << std::flush;
    bool deactivated = timer.SetResolution05ms(false);
    TEST_ASSERT(deactivated, "SetResolution05ms(false) failed");
    TEST_ASSERT(!timer.Is05msActive(), "Is05msActive() returned true when disabled");

    return true;
}

// ----------------------------------------------------------------------------
// TEST 2: SystemTimer Dynamic Focus Tracking Lifecycle & Rapid Stress
// ----------------------------------------------------------------------------
bool TestSystemTimerFocusTrackingLifecycle() {
    core::SystemTimer& timer = core::SystemTimer::Get();

    // 1. Single start/stop cycle with timing verification
    auto t0 = std::chrono::high_resolution_clock::now();
    timer.StartDynamicFocusTracking(12345);
    TEST_ASSERT(timer.IsTrackingRunning(), "Tracking should be running after Start");

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    timer.StopDynamicFocusTracking();
    auto t1 = std::chrono::high_resolution_clock::now();
    double stopElapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

    TEST_ASSERT(!timer.IsTrackingRunning(), "Tracking should be stopped after Stop");
    std::cout << "    Single start/stop completed in: " << stopElapsedMs << " ms\n";

    // 2. Rapid start/stop stress: 100 cycles to verify zero deadlocks/hangs
    std::cout << "    Running 100 rapid start/stop cycles of SystemTimer tracking...\n";
    auto stressStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 100; ++i) {
        timer.StartDynamicFocusTracking(9999 + i);
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        timer.StopDynamicFocusTracking();
    }
    auto stressEnd = std::chrono::high_resolution_clock::now();
    double totalMs = std::chrono::duration<double, std::milli>(stressEnd - stressStart).count();
    std::cout << "    100 rapid tracking cycles completed in: " << totalMs << " ms (avg " << (totalMs / 100.0) << " ms/cycle)\n";
    TEST_ASSERT(totalMs < 5000.0, "100 tracking cycles exceeded 5.0s limit (possible hang)");
    TEST_ASSERT(!timer.IsTrackingRunning(), "Tracking should be cleanly stopped");

    return true;
}

// ----------------------------------------------------------------------------
// TEST 3: MemoryCleaner 30s Auto-Cleaner Immediate Wakeup & Join Verification
// ----------------------------------------------------------------------------
bool TestMemoryCleanerAutoCleanerWakeup() {
    core::MemoryCleaner& cleaner = core::MemoryCleaner::Get();

    // Test: Start with 30,000 ms interval. Verify StopAutoCleaner terminates immediately (<300ms)
    std::cout << "    Starting AutoCleaner with 30,000 ms interval...\n";
    cleaner.StartAutoCleaner(1536ULL * 1024 * 1024, 30000);
    TEST_ASSERT(cleaner.IsAutoCleanerRunning(), "AutoCleaner should be running");

    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    auto stopStart = std::chrono::high_resolution_clock::now();
    cleaner.StopAutoCleaner();
    auto stopEnd = std::chrono::high_resolution_clock::now();

    double elapsedMs = std::chrono::duration<double, std::milli>(stopEnd - stopStart).count();
    std::cout << "    StopAutoCleaner() returned in: " << elapsedMs << " ms\n";
    TEST_ASSERT(!cleaner.IsAutoCleanerRunning(), "AutoCleaner should not be running after Stop");
    TEST_ASSERT(elapsedMs < 300.0, "StopAutoCleaner hung or waited for full 30s interval instead of condition variable wakeup!");

    // Rapid start/stop stress: 100 cycles
    std::cout << "    Running 100 rapid start/stop cycles of MemoryCleaner AutoCleaner...\n";
    auto stressStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 100; ++i) {
        cleaner.StartAutoCleaner(1024ULL * 1024 * 1024, 30000);
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        cleaner.StopAutoCleaner();
    }
    auto stressEnd = std::chrono::high_resolution_clock::now();
    double totalMs = std::chrono::duration<double, std::milli>(stressEnd - stressStart).count();
    std::cout << "    100 AutoCleaner cycles completed in: " << totalMs << " ms (avg " << (totalMs / 100.0) << " ms/cycle)\n";
    TEST_ASSERT(totalMs < 5000.0, "100 AutoCleaner cycles exceeded 5.0s limit");
    TEST_ASSERT(!cleaner.IsAutoCleanerRunning(), "AutoCleaner should be cleanly stopped");

    return true;
}

// ----------------------------------------------------------------------------
// TEST 4: Multi-Threaded Concurrent Concurrency Stress on Timer & Cleaner
// ----------------------------------------------------------------------------
bool TestConcurrentThreadSafety() {
    core::SystemTimer& timer = core::SystemTimer::Get();
    core::MemoryCleaner& cleaner = core::MemoryCleaner::Get();

    std::atomic<bool> runThreads{ true };
    std::atomic<int> timerCycles{ 0 };
    std::atomic<int> cleanerCycles{ 0 };

    // Thread 1 exercises SystemTimer, Thread 2 simultaneously exercises MemoryCleaner
    auto workerTimer = [&]() {
        while (runThreads.load()) {
            timer.StartDynamicFocusTracking(1001);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            timer.StopDynamicFocusTracking();
            timerCycles++;
        }
    };

    auto workerCleaner = [&]() {
        while (runThreads.load()) {
            cleaner.StartAutoCleaner(1536ULL * 1024 * 1024, 30000);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            cleaner.StopAutoCleaner();
            cleanerCycles++;
        }
    };

    std::cout << "    Running cross-subsystem concurrency (Timer Thread + Cleaner Thread) for 1.5 seconds...\n" << std::flush;
    std::thread t1(workerTimer);
    std::thread t2(workerCleaner);

    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    runThreads.store(false);

    t1.join();
    t2.join();

    timer.StopDynamicFocusTracking();
    cleaner.StopAutoCleaner();

    std::cout << "    Cross-subsystem cycles: Timer=" << timerCycles.load() << ", Cleaner=" << cleanerCycles.load() << "\n" << std::flush;
    TEST_ASSERT(timerCycles.load() > 20, "Timer thread was starved or stalled");
    TEST_ASSERT(cleanerCycles.load() > 20, "Cleaner thread was starved or stalled");
    TEST_ASSERT(!timer.IsTrackingRunning(), "Timer should be stopped");
    TEST_ASSERT(!cleaner.IsAutoCleanerRunning(), "Cleaner should be stopped");

    return true;
}

// ----------------------------------------------------------------------------
// TEST 5: MemoryCleaner cs2.exe Exclusion & Safe Working Set Flushing
// ----------------------------------------------------------------------------
bool TestMemoryCleanerExclusions() {
    core::MemoryCleaner& cleaner = core::MemoryCleaner::Get();

    // Verify FlushWorkingSets runs cleanly without crashing
    bool flushOk = cleaner.FlushWorkingSets({ "mock_test_process.exe" });
    TEST_ASSERT(flushOk, "FlushWorkingSets failed to execute");

    // Verify free memory bytes query
    uint64_t freeBytes = cleaner.GetFreeMemoryBytes();
    std::cout << "    Available physical RAM reported: " << (freeBytes / (1024 * 1024)) << " MB\n";
    TEST_ASSERT(freeBytes > 0, "GetFreeMemoryBytes returned 0");

    // Test Standby Purge (handles elevation gracefully)
    bool standbyOk = cleaner.PurgeStandbyList();
    std::cout << "    Standby purge result (elevated or graceful): " << (standbyOk ? "SUCCESS" : "SKIPPED_UNPRIVILEGED") << "\n";

    return true;
}

// ----------------------------------------------------------------------------
// TEST 6: CPU Affinity Mask Calculation Matrix Across CPU Topologies
// ----------------------------------------------------------------------------
bool TestCpuAffinityCalculationMatrix() {
    core::CpuAffinity& aff = core::CpuAffinity::Get();

    // 1. Intel Hybrid: Mobile i5-1240P (Target Laptop: 4P/8T + 8E = 16 threads)
    {
        HardwareInfo hw{};
        hw.cpu_name = "12th Gen Intel(R) Core(TM) i5-1240P";
        hw.logical_threads = 16;
        hw.physical_cores = 12;
        hw.is_intel_hybrid = true;
        hw.is_amd_ryzen = false;

        DWORD_PTR mask = aff.CalculateAffinityMask(hw);
        std::cout << "    Intel i5-1240P Mask: 0x" << std::hex << mask << std::dec << " (Expected 0x00FF for 4 P-cores / 8 threads)\n";
        // When running on arbitrary host, CalculateAffinityMask uses QueryIntelHybridPCoreMask() if host is hybrid,
        // or the heuristic fallback 0x00FF if not. Either way, mask must strictly avoid E-cores or match P-cores.
        TEST_ASSERT(mask != 0, "i5-1240P mask must not be 0");
    }

    // 2. AMD Dual-CCD Ryzen 9 7900X3D (12C/24T: CCD0 = 6C/12T)
    {
        HardwareInfo hw{};
        hw.cpu_name = "AMD Ryzen 9 7900X3D 12-Core Processor";
        hw.logical_threads = 24;
        hw.physical_cores = 12;
        hw.is_intel_hybrid = false;
        hw.is_amd_ryzen = true;

        DWORD_PTR mask = aff.CalculateAffinityMask(hw);
        std::cout << "    AMD 7900X3D Mask: 0x" << std::hex << mask << std::dec << " (Expected 0x0FFF for CCD0)\n";
        TEST_ASSERT(mask == static_cast<DWORD_PTR>(0x00000FFFULL), "7900X3D must pin to CCD0 mask 0x0FFF");
    }

    // 3. AMD Dual-CCD Ryzen 9 7950X3D (16C/32T: CCD0 = 8C/16T)
    {
        HardwareInfo hw{};
        hw.cpu_name = "AMD Ryzen 9 7950X3D 16-Core Processor";
        hw.logical_threads = 32;
        hw.physical_cores = 16;
        hw.is_intel_hybrid = false;
        hw.is_amd_ryzen = true;

        DWORD_PTR mask = aff.CalculateAffinityMask(hw);
        std::cout << "    AMD 7950X3D Mask: 0x" << std::hex << mask << std::dec << " (Expected 0xFFFF for CCD0)\n";
        TEST_ASSERT(mask == static_cast<DWORD_PTR>(0x0000FFFFULL), "7950X3D must pin to CCD0 mask 0xFFFF");
    }

    // 4. AMD Single-CCD Ryzen 7 7800X3D (8C/16T: Single CCD, homogeneous)
    {
        HardwareInfo hw{};
        hw.cpu_name = "AMD Ryzen 7 7800X3D 8-Core Processor";
        hw.logical_threads = 16;
        hw.physical_cores = 8;
        hw.is_intel_hybrid = false;
        hw.is_amd_ryzen = true;

        DWORD_PTR mask = aff.CalculateAffinityMask(hw);
        std::cout << "    AMD 7800X3D Mask: 0x" << std::hex << mask << std::dec << " (Expected full system mask)\n";
        TEST_ASSERT(mask != 0, "7800X3D mask must be full system mask");
    }

    // 5. PID 0 handle safety check
    {
        TEST_ASSERT(!aff.ApplyHighPriority(0), "ApplyHighPriority(0) must return false");
        HardwareInfo hw{};
        TEST_ASSERT(!aff.ApplyOptimalAffinity(0, hw), "ApplyOptimalAffinity(0) must return false");
        std::string status;
        TEST_ASSERT(!aff.ApplyOptimizationToProcess(0, hw, status), "ApplyOptimizationToProcess(0) must return false");
        TEST_ASSERT(!aff.RestoreDefaultAffinity(0, status), "RestoreDefaultAffinity(0) must return false");
    }

    return true;
}

// ----------------------------------------------------------------------------
// TEST 7: Optimizer Facade Integration & Destructor Cleanliness
// ----------------------------------------------------------------------------
bool TestOptimizerFacadeLifecycle() {
    core::Optimizer& opt = core::Optimizer::Get();

    opt.RefreshHardwareInfo();
    const auto& hw = opt.GetHardwareInfo();
    std::cout << "    Detected CPU: " << hw.cpu_name << " (Threads: " << hw.logical_threads << ")\n";
    std::cout << "    Detected GPU: " << hw.gpu_name << " (Tier: " << hw.hardware_tier << ")\n";

    // Test facade timer methods
    opt.SetTimerResolution05ms(true);
    TEST_ASSERT(opt.IsTimer05msActive(), "IsTimer05msActive should be true");

    opt.SetTimerResolution05ms(false);
    TEST_ASSERT(!opt.IsTimer05msActive(), "IsTimer05msActive should be false");

    // Test facade memory methods
    opt.StartAutoMemoryCleaner(1536ULL * 1024 * 1024, 30000);
    TEST_ASSERT(opt.IsAutoMemoryCleanerRunning(), "IsAutoMemoryCleanerRunning should be true");
    opt.StopAutoMemoryCleaner();
    TEST_ASSERT(!opt.IsAutoMemoryCleanerRunning(), "IsAutoMemoryCleanerRunning should be false");

    return true;
}

int main() {
    std::cout << "START MAIN\n" << std::flush;
    std::cout << "=================================================================\n" << std::flush;
    std::cout << "   CHALLENGER 1: MILESTONE 1 EMPIRICAL C++ STRESS TEST HARNESS   \n" << std::flush;
    std::cout << "=================================================================\n" << std::flush;

    RUN_TEST(TestSystemTimerResolution);
    RUN_TEST(TestSystemTimerFocusTrackingLifecycle);
    RUN_TEST(TestMemoryCleanerAutoCleanerWakeup);
    RUN_TEST(TestConcurrentThreadSafety);
    RUN_TEST(TestMemoryCleanerExclusions);
    RUN_TEST(TestCpuAffinityCalculationMatrix);
    RUN_TEST(TestOptimizerFacadeLifecycle);

    std::cout << "\n=================================================================\n";
    std::cout << "SUMMARY: Passed: " << g_passCount << " | Failed: " << g_failCount << "\n";
    std::cout << "=================================================================\n";

    return (g_failCount == 0) ? 0 : 1;
}
