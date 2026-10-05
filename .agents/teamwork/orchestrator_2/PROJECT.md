# Project: CS2 Extreme Optimizer & Universal Frame Generation (Night Sprint)

## Architecture

The system optimizer uses a strictly **external, zero-injection architecture** operating 100% out-of-process via legal Win32 APIs, Windows Registry, Source 2 CFGs, and D3D11 overlay presentation.

```
+---------------------------------------------------------------------------------------------------+
|                                        cs2-optimizer.exe                                          |
|                                                                                                   |
|  +-----------------------+  +--------------------------+  +------------------------------------+  |
|  |     GUI Presentation  |  |   Universal Frame Gen    |  |        Core Optimizer Facade       |  |
|  | - ImGui DX11 Overlay  |  | - IDXGIOutputDuplication |  | - Hardware Discovery & Telemetry   |  |
|  | - Hotkeys (RSHIFT/INS)|  | - Double-Buffer Ring     |  | - 1080x950 / Resolution Presets    |  |
|  | - 1-Click Profiles:   |  | - HLSL Interp Shader     |  | - Safe Potato LOD Bias (0% .vpk)   |  |
|  |   * Tournament ZeroLat|  | - Hardware Cursor Mask   |  | - Subsystem Coordination           |  |
|  |   * Extreme Potato FG |  +--------------------------+  +------------------------------------+  |
|  | - 1-Click Restore All |                                                  |                     |
|  +-----------------------+                                                  v                     |
|              |                                            +------------------------------------+  |
|              |                                            |    Modular Subsystems (src/core)   |  |
|              |                                            | - SystemTimer (0.5ms + Focus Hook) |  |
|              |                                            | - CpuAffinity (P-Cores / CCD0)     |  |
|              |                                            | - MemoryCleaner (Auto-ISLC 30s)    |  |
|              |                                            | - NetworkOptimizer (Nagle/MMCSS)   |  |
|              |                                            | - ConfigGenerator (Sub-Tick/Audio) |  |
|              |                                            | - WindowsTweaks (DWM/GameBar/Quant)|  |
|              |                                            +------------------------------------+  |
+--------------+--------------------------------------------------------------+---------------------+
               |                                                              |
               v                                                              v
+-------------------------------+                            +--------------------------------------+
|  D3D11 / Desktop Composition  |                            | Win32 / NT / Registry / Source 2 Cfg  |
|  (<7% CPU, 0% cursor trail)   |                            | (0% memory access, 100% VAC Safe)    |
+-------------------------------+                            +--------------------------------------+
```

### Security & VAC / Faceit Anti-Cheat Invariants
1. **Zero Memory Tampering**: NO `WriteProcessMemory`, NO `VirtualAllocEx`, NO `CreateRemoteThread`, NO `SetWindowsHookEx`.
2. **Safe Process Handle Rights**: `OpenProcess` strictly requests `PROCESS_SET_INFORMATION` (0x0200) for priority/affinity and `PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION` (0x1100).
3. **Zero Game Working Set Flushing**: `cs2.exe` is explicitly excluded from working set trims.
4. **100% sv_pure 1 Compliance**: 0% `.vpk` modification. All graphics tweaks use `cs2_video.txt`, `cs2_fps_boost.cfg`, and driver registry keys.

---

## Feature Inventory

| # | Feature | Description | Milestone | Source |
|---|---------|-------------|-----------|--------|
| F1-F15 | Baseline MVP Features | Resolution 1080x950, HDR bypass, FSR, safe LOD, backup/restore, DXGI framegen x2/x3, HUD counter, 188 existing tests. | Baseline | MVP Sprint |
| F16 | VAC & Faceit AC Safety Guarantee (R1) | Zero-injection, PE IAT audit clean, safe process rights (0x0200, 0x1100), 0% VPK alteration. | M1 | TODO_QUEUE R1 |
| F17 | 0.5 ms System Timer Resolution (R2) | `NtSetTimerResolution` (5000 in 100ns units), `GlobalTimerResolutionRequests=1`, `timeBeginPeriod(1)`. | M1 | TODO_QUEUE R2 |
| F18 | Dynamic Window Focus Latency Tracker (R2) | Background thread checks `GetForegroundWindow()`; engages 0.5ms only when `cs2.exe` has focus; auto-resets on Alt-Tab and exit. | M1 | TODO_QUEUE R2 |
| F19 | Safe High Priority Class (R3) | Sets `HIGH_PRIORITY_CLASS` via `OpenProcess(PROCESS_SET_INFORMATION)`. | M1 | TODO_QUEUE R3 |
| F20 | Intel Hybrid P-Core Topology & Affinity (R3) | Maps `cs2.exe` exclusively to performance P-cores via `SetProcessAffinityMask` on 12th-14th gen CPUs. | M1 | TODO_QUEUE R3 |
| F21 | AMD Ryzen 3D V-Cache CCD0 Isolation (R3) | Pins `cs2.exe` to CCD0 on dual-CCD Ryzen X3D (7900X3D/7950X3D); eliminates harmful `-threads` parameter. | M1 | TODO_QUEUE R3 |
| F22 | RAM Standby List Cleaner (R4) | Purges Windows Standby List cache via `NtSetSystemInformation(SystemMemoryListInformation=80, MemoryPurgeStandbyList=4)`. | M1 | TODO_QUEUE R4 |
| F23 | Auto-ISLC Background Monitor (R4) | 30s background thread monitoring free RAM via `GlobalMemoryStatusEx`; triggers purge if free RAM < 1.5 GB; excludes cs2.exe. | M1 | TODO_QUEUE R4 |
| F24 | Nagle Algorithm Disable (R5) | Sets `TCPNoDelay=1` and `TcpAckFrequency=1` in `HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces\{GUID}`. | M2 | TODO_QUEUE R5 |
| F25 | MMCSS Network Throttling Removal (R5) | Sets `NetworkThrottlingIndex=0xFFFFFFFF` and `SystemResponsiveness=0` in multimedia SystemProfile. | M2 | TODO_QUEUE R5 |
| F26 | Source 2 Sub-Tick Network CFG (R5) | Generates `cl_net_buffer_ticks 0` and `rate 1000000` in `cs2_fps_boost.cfg` / `autoexec.cfg`. | M2 | TODO_QUEUE R5 |
| F27 | Steam Audio CPU Offloading CFG (R5) | Generates `snd_steamaudio_enable_perspective_correction 0`, `snd_spatialize_lerp 0`, `snd_headphone_eq 0`, `voice_always_sample_mic false`. | M2 | TODO_QUEUE R5 |
| F28 | GameBarPresenceWriter Registry Disable (R6) | Disables GameBar presence hook via `ActivatableClassId` (`ActivationType=0`). | M3 | TODO_QUEUE R6 |
| F29 | Windows Scheduler Quantum Tuning (R6) | Sets `Win32PrioritySeparation=0x26` (38 dec) for short variable quantum 3:1. | M3 | TODO_QUEUE R6 |
| F30 | Core Unparking Configuration (R6) | Applies `powercfg` settings disabling CPU core parking (`CPMINCORES 100%`). | M3 | TODO_QUEUE R6 |
| F31 | Disable Fullscreen Optimizations (R6) | Sets `~ DISABLEDXMAXIMIZEDWINDOWEDMODE` for `cs2.exe`. | M3 | TODO_QUEUE R6 |
| F32 | 1-Click GUI Profiles in ImGui (R6) | Profile switching: «Турнир / Киберспорт (Zero Latency)» vs «Экстремальный FPS (Potato Boost)» in `Menu.cpp`. | M3 | TODO_QUEUE R6 |
| F33 | 1-Click System Restore Button (R6) | Atomically restores all registry keys, power scheme settings, and game CFGs to system defaults. | M3 | TODO_QUEUE R6 |
| F34 | Tier 5 E2E Test Suite Expansion | 34 automated tests in `tests/e2e/test_tier5_sprint_backlog.py` auto-discovered by `run_tests.bat` (total 222 tests). | M4 | TODO_QUEUE R6 |
| F35 | Clean MSBuild Release x64 Compilation | 0 errors and 0 critical warnings in `bin\Release\cs2-optimizer.exe`. | M4 | Acceptance Criteria |
| F36 | Sprint Reporting & Git Commit Closure | Closes all items in `TODO_QUEUE.md` with `feat: ...` git commits; creates `SPRINT_REPORT.md` and `.agent/pitfall_registry.md`. | M5 | Acceptance Criteria |

---

## Milestones

| # | Name | Scope | Dependencies | Status |
|---|------|-------|-------------|--------|
| M1 | Low-Level OS & Hardware Subsystems | Features F16, F17, F18, F19, F20, F21, F22, F23: `SystemTimer` (0.5ms + dynamic focus hook), `CpuAffinity` (P-cores / CCD0 / high priority), `MemoryCleaner` (Auto-ISLC 30s + Standby purge). | Baseline | DONE |
| M2 | Network, Audio, Windows Tweaks & GUI Profiles | Features F24, F25, F26, F27, F28, F29, F30, F31, F32, F33: `NetworkOptimizer` (Nagle off, MMCSS unthrottled), `ConfigGenerator` (sub-tick CFG, Steam Audio offload), `WindowsTweaks` (GameBar off, quantum 0x26, core unparking, FSO off), 1-Click Profiles & 1-Click Restore in `Menu.cpp`. | M1 | IN_PROGRESS |
| M3 | E2E Tier 5 Test Suite Expansion & MSBuild Verification | Features F34, F35: `tests/e2e/test_tier5_sprint_backlog.py` (34 new tests, 222 total), MSBuild Release x64 0 errors/warnings. | M1, M2 | PLANNED |
| M4 | Sprint Documentation, Pitfall Registry & Backlog Closure | Feature F36: Close all `TODO_QUEUE.md` items with `feat: ...` git commits; publish `SPRINT_REPORT.md` and `.agent/pitfall_registry.md`. | M3 | PLANNED |

---

## Interface Contracts

### 1. `SystemTimer` (`src/core/SystemTimer.hpp`)
```cpp
namespace core {
    class SystemTimer {
    public:
        static SystemTimer& Get();
        bool Initialize();
        void Shutdown();
        bool SetResolution05ms(bool enable);
        bool Is05msActive() const;
        void StartDynamicFocusTracking(DWORD targetPid);
        void StopDynamicFocusTracking();
        bool IsWindowFocused() const;
    };
}
```

### 2. `CpuAffinity` (`src/core/CpuAffinity.hpp`)
```cpp
namespace core {
    class CpuAffinity {
    public:
        static CpuAffinity& Get();
        bool ApplyHighPriority(DWORD pid);
        bool ApplyOptimalAffinity(DWORD pid, const HardwareInfo& hw);
        DWORD_PTR CalculateAffinityMask(const HardwareInfo& hw);
        bool IsIntelHybrid() const;
        bool IsAmdDualCcdX3D() const;
    };
}
```

### 3. `MemoryCleaner` (`src/core/MemoryCleaner.hpp`)
```cpp
namespace core {
    class MemoryCleaner {
    public:
        static MemoryCleaner& Get();
        bool PurgeStandbyList();
        bool FlushWorkingSets(const std::vector<std::string>& excludedProcesses);
        void StartAutoCleaner(uint64_t thresholdBytes = 1536ULL * 1024 * 1024, uint32_t intervalMs = 30000);
        void StopAutoCleaner();
        bool IsAutoCleanerRunning() const;
        uint64_t GetFreeMemoryBytes() const;
    };
}
```

### 4. `NetworkOptimizer` (`src/core/NetworkOptimizer.hpp`)
```cpp
namespace core {
    class NetworkOptimizer {
    public:
        static NetworkOptimizer& Get();
        bool DisableNagleAlgorithm(std::string& status);
        bool RemoveMmcSSNetworkThrottling(std::string& status);
        bool RestoreNetworkDefaults(std::string& status);
    };
}
```

### 5. `ConfigGenerator` (`src/core/ConfigGenerator.hpp`)
```cpp
namespace core {
    class ConfigGenerator {
    public:
        static ConfigGenerator& Get();
        bool GenerateSubTickCfg(const std::string& csgoCfgPath, std::string& status);
        bool ApplySteamAudioOptimizations(const std::string& csgoCfgPath, std::string& status);
        bool RestoreConfigDefaults(const std::string& csgoCfgPath, std::string& status);
    };
}
```

### 6. `WindowsTweaks` (`src/core/WindowsTweaks.hpp`)
```cpp
namespace core {
    class WindowsTweaks {
    public:
        static WindowsTweaks& Get();
        bool DisableGameBarPresence(std::string& status);
        bool SetWin32PrioritySeparation(DWORD value, std::string& status);
        bool SetCoreUnparking(bool disableParking, std::string& status);
        bool SetDisableFullscreenOptimizations(const std::string& cs2ExePath, bool disable, std::string& status);
        bool RestoreAllDefaults(std::string& status);
    };
}
```

---

## Code Layout

```
C:\Users\User\Desktop\Projects\cs2-optimizer\
├── cs2-optimizer.sln
├── cs2-optimizer.vcxproj
├── README.md
├── PROJECT.md
├── TODO_QUEUE.md
├── SPRINT_REPORT.md (upon completion)
├── .agent/
│   └── pitfall_registry.md
├── src/
│   ├── main.cpp
│   ├── core/
│   │   ├── Optimizer.hpp / .cpp
│   │   ├── SystemTimer.hpp / .cpp
│   │   ├── CpuAffinity.hpp / .cpp
│   │   ├── MemoryCleaner.hpp / .cpp
│   │   ├── NetworkOptimizer.hpp / .cpp
│   │   ├── ConfigGenerator.hpp / .cpp
│   │   └── WindowsTweaks.hpp / .cpp
│   ├── framegen/
│   │   ├── FrameGenerator.hpp / .cpp
│   │   └── FrameGenShader.h
│   ├── gui/
│   │   ├── Window.hpp / .cpp
│   │   └── Menu.hpp / .cpp
│   └── external/imgui/
└── tests/
    └── e2e/
        ├── run_tests.bat
        ├── run_tests.py
        ├── test_common.py
        ├── test_tier1_feature.py
        ├── test_tier2_boundary.py
        ├── test_tier3_pairwise.py
        ├── test_tier4_realworld.py
        └── test_tier5_sprint_backlog.py (NEW - 34 tests)
```
