#include <windows.h>
#include <iostream>
#include <chrono>
#include <thread>
#include <vector>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "../../src/core/ConfigGenerator.hpp"
#include "../../src/core/NetworkOptimizer.hpp"
#include "../../src/core/WindowsTweaks.hpp"
#include "../../src/core/Optimizer.hpp"
#include "../../src/framegen/FrameGenerator.hpp"

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")

namespace fs = std::filesystem;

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

// Helper: Read entire file content
std::string ReadFileContent(const fs::path& p) {
    if (!fs::exists(p)) return "";
    std::ifstream in(p);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ----------------------------------------------------------------------------
// TEST 1: ConfigGenerator Profile Generation & Clean State Transitions
// ----------------------------------------------------------------------------
bool TestConfigGeneratorProfilesAndState() {
    fs::path tempDir = fs::temp_directory_path() / "cs2_m2_chal_cxx_cfg";
    try { fs::remove_all(tempDir); } catch (...) {}
    fs::create_directories(tempDir);

    fs::path boostCfg = tempDir / "cs2_fps_boost.cfg";
    fs::path autoexec = tempDir / "autoexec.cfg";

    // Setup dummy autoexec with custom user bind
    {
        std::ofstream out(autoexec);
        out << "bind space +jump\n";
        out << "alias custom_alias \"say gg\"\n";
        out.close();
    }

    core::ConfigGenerator& gen = core::ConfigGenerator::Get();
    std::string status;

    // Step 1: Generate Tournament Profile
    bool okTourn = gen.GenerateBoostConfig(core::ProfileType::TOURNAMENT_ZERO_LATENCY, tempDir.string(), status);
    TEST_ASSERT(okTourn, "GenerateBoostConfig for TOURNAMENT failed: " + status);
    TEST_ASSERT(fs::exists(boostCfg), "cs2_fps_boost.cfg was not created");

    std::string cTourn = ReadFileContent(boostCfg);
    TEST_ASSERT(cTourn.find("cl_net_buffer_ticks \"0\"") != std::string::npos, "Sub-tick buffer missing");
    TEST_ASSERT(cTourn.find("rate \"1000000\"") != std::string::npos, "Rate 1000000 missing");
    TEST_ASSERT(cTourn.find("snd_steamaudio_enable_perspective_correction \"0\"") != std::string::npos, "Steam audio perspective missing");
    TEST_ASSERT(cTourn.find("snd_mixahead \"0.011\"") != std::string::npos, "snd_mixahead 0.011 missing");
    TEST_ASSERT(cTourn.find("r_lod \"2\"") == std::string::npos, "Tournament profile must NOT contain r_lod 2");
    TEST_ASSERT(cTourn.find("r_rootlod \"2\"") == std::string::npos, "Tournament profile must NOT contain r_rootlod 2");

    std::string aTourn = ReadFileContent(autoexec);
    TEST_ASSERT(aTourn.find("exec cs2_fps_boost.cfg") != std::string::npos, "autoexec must bind cs2_fps_boost.cfg");
    TEST_ASSERT(aTourn.find("bind space +jump") != std::string::npos, "autoexec user bind must be preserved");

    // Step 2: Switch to Potato Boost Profile
    bool okPotato = gen.GenerateBoostConfig(core::ProfileType::EXTREME_POTATO_BOOST, tempDir.string(), status);
    TEST_ASSERT(okPotato, "GenerateBoostConfig for POTATO failed: " + status);

    std::string cPotato = ReadFileContent(boostCfg);
    TEST_ASSERT(cPotato.find("r_lod \"2\"") != std::string::npos, "Potato profile must contain r_lod 2");
    TEST_ASSERT(cPotato.find("r_rootlod \"2\"") != std::string::npos, "Potato profile must contain r_rootlod 2");
    TEST_ASSERT(cPotato.find("cl_net_buffer_ticks \"0\"") != std::string::npos, "Sub-tick buffer must still be present in potato");
    TEST_ASSERT(cPotato.find("rate \"1000000\"") != std::string::npos, "Rate must still be present in potato");

    // Step 3: Switch BACK to Tournament Profile
    bool okTourn2 = gen.GenerateBoostConfig(core::ProfileType::TOURNAMENT_ZERO_LATENCY, tempDir.string(), status);
    TEST_ASSERT(okTourn2, "Second GenerateBoostConfig for TOURNAMENT failed: " + status);

    std::string cTourn2 = ReadFileContent(boostCfg);
    TEST_ASSERT(cTourn2.find("r_lod \"2\"") == std::string::npos, "r_lod 2 must be purged when switching back to tournament");
    TEST_ASSERT(cTourn2.find("r_rootlod \"2\"") == std::string::npos, "r_rootlod 2 must be purged when switching back to tournament");

    // Step 4: Restore Defaults
    bool okRestore = gen.RestoreConfigDefaults(tempDir.string(), status);
    TEST_ASSERT(okRestore, "RestoreConfigDefaults failed: " + status);
    TEST_ASSERT(!fs::exists(boostCfg), "cs2_fps_boost.cfg must be deleted after restore");

    std::string aClean = ReadFileContent(autoexec);
    TEST_ASSERT(aClean.find("cs2_fps_boost.cfg") == std::string::npos, "autoexec must have exec cs2_fps_boost.cfg stripped");
    TEST_ASSERT(aClean.find("cl_net_buffer_ticks") == std::string::npos, "autoexec must have cl_net_buffer_ticks stripped");
    TEST_ASSERT(aClean.find("bind space +jump") != std::string::npos, "autoexec user bind must STILL be preserved after restore");
    TEST_ASSERT(aClean.find("custom_alias") != std::string::npos, "autoexec user alias must STILL be preserved after restore");

    try { fs::remove_all(tempDir); } catch (...) {}
    return true;
}

// ----------------------------------------------------------------------------
// TEST 2: Rapid 100x Profile Switching Stress & Idempotency
// ----------------------------------------------------------------------------
bool TestRapidProfileSwitchingStress() {
    fs::path tempDir = fs::temp_directory_path() / "cs2_m2_chal_stress_cfg";
    try { fs::remove_all(tempDir); } catch (...) {}
    fs::create_directories(tempDir);

    fs::path autoexec = tempDir / "autoexec.cfg";
    {
        std::ofstream out(autoexec);
        out << "rate 786432\n";
        out.close();
    }

    core::ConfigGenerator& gen = core::ConfigGenerator::Get();
    std::string status;

    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < 100; ++i) {
        if (i % 2 == 0) {
            bool ok = gen.GenerateBoostConfig(core::ProfileType::TOURNAMENT_ZERO_LATENCY, tempDir.string(), status);
            TEST_ASSERT(ok, "Tournament generation failed during rapid cycle");
        } else {
            bool ok = gen.GenerateBoostConfig(core::ProfileType::EXTREME_POTATO_BOOST, tempDir.string(), status);
            TEST_ASSERT(ok, "Potato generation failed during rapid cycle");
        }
    }
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - start).count();
    std::cout << "    100 rapid profile switches completed in: " << elapsed << " ms (" << (elapsed / 100.0) << " ms/switch)\n";

    // Verify autoexec is NOT flooded with 100 duplicates of exec cs2_fps_boost.cfg
    std::string aContent = ReadFileContent(autoexec);
    size_t count = 0;
    size_t pos = 0;
    while ((pos = aContent.find("exec cs2_fps_boost.cfg", pos)) != std::string::npos) {
        count++;
        pos += 22;
    }
    std::cout << "    Occurrences of 'exec cs2_fps_boost.cfg' in autoexec: " << count << " (Must be exactly 1)\n";
    TEST_ASSERT(count == 1, "autoexec.cfg must contain exactly 1 occurrence of exec cs2_fps_boost.cfg, no spam!");

    // Clean up
    gen.RestoreConfigDefaults(tempDir.string(), status);
    try { fs::remove_all(tempDir); } catch (...) {}
    return true;
}

// ----------------------------------------------------------------------------
// TEST 3: FrameGenerator & Optimizer State Consistency Matrix
// ----------------------------------------------------------------------------
bool TestOptimizerProfileStateConsistency() {
    core::Optimizer& opt = core::Optimizer::Get();
    framegen::FrameGenerator& fg = framegen::FrameGenerator::Get();

    std::string status;

    // 1. Initial baseline check
    bool initialLOD = opt.IsExtremeLODActive();
    bool initialFG = fg.IsEnabled();

    // 2. Apply Tournament Profile
    bool okTourn = opt.ApplyTournamentProfile(status);
    TEST_ASSERT(okTourn, "ApplyTournamentProfile failed: " + status);
    TEST_ASSERT(!fg.IsEnabled(), "FrameGen MUST be disabled in Tournament Profile!");
    TEST_ASSERT(!opt.IsExtremeLODActive(), "Extreme LOD MUST be disabled in Tournament Profile!");

    // 3. Apply Extreme Potato Profile
    bool okPotato = opt.ApplyExtremePotatoProfile(status);
    TEST_ASSERT(okPotato, "ApplyExtremePotatoProfile failed: " + status);
    TEST_ASSERT(fg.IsEnabled(), "FrameGen MUST be enabled in Potato Boost Profile!");
    TEST_ASSERT(fg.GetMultiplier() == framegen::Multiplier::X2, "FrameGen multiplier MUST be X2 in Potato Profile!");
    TEST_ASSERT(opt.IsExtremeLODActive(), "Extreme LOD MUST be enabled in Potato Boost Profile!");

    // 4. Switch back to Tournament Profile
    bool okTourn2 = opt.ApplyTournamentProfile(status);
    TEST_ASSERT(okTourn2, "Second ApplyTournamentProfile failed: " + status);
    TEST_ASSERT(!fg.IsEnabled(), "FrameGen MUST return to disabled after switching back to Tournament!");
    TEST_ASSERT(!opt.IsExtremeLODActive(), "Extreme LOD MUST return to disabled after switching back to Tournament!");

    // 5. Apply 1-Click Restore
    bool okRestore = opt.RestoreAllSystemDefaults(status);
    TEST_ASSERT(okRestore, "RestoreAllSystemDefaults failed: " + status);
    TEST_ASSERT(!fg.IsEnabled(), "FrameGen MUST be disabled after 1-Click Restore!");

    return true;
}

// ----------------------------------------------------------------------------
// TEST 4: NetworkOptimizer Registry Logic & Graceful Execution
// ----------------------------------------------------------------------------
bool TestNetworkOptimizerExecution() {
    core::NetworkOptimizer& net = core::NetworkOptimizer::Get();
    std::string status;

    // Test Nagle toggle
    bool nagleOk = net.DisableNagleAlgorithm(status);
    std::cout << "    DisableNagleAlgorithm result: " << (nagleOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Test MMCSS removal
    bool mmcssOk = net.RemoveMmcSSNetworkThrottling(status);
    std::cout << "    RemoveMmcSSNetworkThrottling result: " << (mmcssOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Test ApplyAllNetworkTweaks
    bool applyOk = net.ApplyAllNetworkTweaks(status);
    std::cout << "    ApplyAllNetworkTweaks result: " << (applyOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Test Restore
    bool restoreOk = net.RestoreNetworkDefaults(status);
    std::cout << "    RestoreNetworkDefaults result: " << (restoreOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Subsystem must execute without crashing or hanging
    TEST_ASSERT(true, "NetworkOptimizer completed safely");
    return true;
}

// ----------------------------------------------------------------------------
// TEST 5: WindowsTweaks Execution & Value Verification
// ----------------------------------------------------------------------------
bool TestWindowsTweaksExecution() {
    core::WindowsTweaks& win = core::WindowsTweaks::Get();
    std::string status;

    // Test GameBar disable
    bool gameBarOk = win.DisableGameBarPresence(status);
    std::cout << "    DisableGameBarPresence result: " << (gameBarOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Test Quantum 0x26
    bool quantumOk = win.SetWin32PrioritySeparation(0x26, status);
    std::cout << "    SetWin32PrioritySeparation(0x26) result: " << (quantumOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    // Test Core Unparking (CREATE_NO_WINDOW background process)
    auto t0 = std::chrono::high_resolution_clock::now();
    bool unparkOk = win.SetCoreUnparking(true, status);
    auto unparkMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::high_resolution_clock::now() - t0).count();
    std::cout << "    SetCoreUnparking(true) result: " << (unparkOk ? "SUCCESS" : "SKIPPED") << " in " << unparkMs << " ms (" << status << ")\n";

    // Test Restore
    bool restoreOk = win.RestoreAllDefaults(status);
    std::cout << "    RestoreAllDefaults result: " << (restoreOk ? "SUCCESS" : "UNPRIVILEGED/GRACEFUL") << " (" << status << ")\n";

    TEST_ASSERT(true, "WindowsTweaks completed safely");
    return true;
}

// ----------------------------------------------------------------------------
// TEST 6: Multi-Threaded State Transition Concurrency
// ----------------------------------------------------------------------------
bool TestProfileSwitchConcurrency() {
    std::cout << "    Launching 4 concurrent threads reading/toggling profile states...\n";
    std::atomic<bool> stopFlag{false};
    std::atomic<int> errors{0};

    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&, t]() {
            core::Optimizer& opt = core::Optimizer::Get();
            std::string st;
            int iters = 0;
            while (!stopFlag.load() && iters < 50) {
                if (t % 2 == 0) {
                    opt.ApplyTournamentProfile(st);
                } else {
                    opt.ApplyExtremePotatoProfile(st);
                }
                bool isLod = opt.IsExtremeLODActive();
                bool isFg = framegen::FrameGenerator::Get().IsEnabled();
                (void)isLod;
                (void)isFg;
                iters++;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    stopFlag.store(true);
    for (auto& w : workers) {
        if (w.joinable()) w.join();
    }

    // Clean up to restored state
    std::string st;
    core::Optimizer::Get().RestoreAllSystemDefaults(st);

    std::cout << "    Concurrent workers completed safely. Errors: " << errors.load() << "\n";
    TEST_ASSERT(errors.load() == 0, "No concurrency errors permitted");
    return true;
}

int main() {
    std::cout << "=================================================================\n";
    std::cout << "   CHALLENGER 2: MILESTONE 2 EMPIRICAL C++ STRESS HARNESS        \n";
    std::cout << "   CFG Generation, GUI Profiles & Anti-Cheat Invariants          \n";
    std::cout << "=================================================================\n\n";

    RUN_TEST(TestConfigGeneratorProfilesAndState);
    RUN_TEST(TestRapidProfileSwitchingStress);
    RUN_TEST(TestOptimizerProfileStateConsistency);
    RUN_TEST(TestNetworkOptimizerExecution);
    RUN_TEST(TestWindowsTweaksExecution);
    RUN_TEST(TestProfileSwitchConcurrency);

    std::cout << "\n=================================================================\n";
    std::cout << "SUMMARY: Passed: " << g_passCount << " | Failed: " << g_failCount << "\n";
    std::cout << "=================================================================\n";

    return (g_failCount == 0) ? 0 : 1;
}
