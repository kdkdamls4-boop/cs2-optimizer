# Comprehensive Architecture & Build Survey Report

**Agent**: Explorer Survey 1 (`explorer_survey_1`) — Architecture & Build Explorer  
**Sprint**: CS2 System Optimizer Autonomous Night Sprint  
**Target Project**: `C:\Users\User\Desktop\Projects\cs2-optimizer`  
**Timestamp**: 2026-10-05T19:58:00Z  

---

## 1. Executive Summary & Survey Objectives

This investigation establishes the definitive architectural blueprint and build configuration analysis for expanding the CS2 System Optimizer from its initial graphics/framegen baseline into the complete system optimization suite required by `TODO_QUEUE.md` and `ORIGINAL_REQUEST.md` (Sprint Backlog R1–R6).

The existing codebase provides a solid, decoupled foundation comprising:
1. Direct3D 11 / DXGI Desktop Duplication frame interpolation engine (`src/framegen/`),
2. Source 2 configuration and potato LOD bias engine (`src/core/Optimizer.*`),
3. Dear ImGui transparent overlay and HUD display (`src/gui/`).

However, the upcoming backlog introduces multi-faceted Windows OS-level optimizations:
- 0.5 ms dynamic multimedia timer resolution coupled to window focus,
- CPU Core Affinity & Priority Manager (Intel Alder/Raptor Lake P-core pinning, AMD Ryzen X3D CCD0 3D V-Cache isolation),
- Background Auto-ISLC RAM / Standby List Purger (30-second interval, <1.5 GB threshold),
- Sub-Tick Network Stack (Nagle algorithm TCPNoDelay/TcpAckFrequency, MMCSS network throttling bypass),
- Windows DWM & scheduler tweaks (GameBar disable, `Win32PrioritySeparation = 0x26`, core unparking via powercfg, fullscreen optimizations),
- Steam Audio offload CFG generator,
- 1-Click Profile switching in the GUI (Tournament/Esports vs Extreme Potato Boost).

This survey evaluates the build toolchain, analyzes the current codebase, designs a clean modular subsystem architecture, and specifies the exact file layout and vcxproj changes needed for implementation.

---

## 2. Current Codebase Inventory & Architecture Audit

### 2.1 File Map & Component Responsibilities

The current source tree under `src/` contains 17 non-external files:

```
src/
├── main.cpp                              # Application entry point, WinMain/Console setup, frame pacing loop
├── core/
│   ├── Optimizer.hpp                     # Central optimizer header, HardwareInfo struct, ResolutionPreset enum
│   └── Optimizer.cpp                     # 1334 lines: Video settings, KeyValues, LOD, Registry, RAM trim, Telemetry
├── framegen/
│   ├── FrameGenerator.hpp                # DXGI duplication engine header, ring buffer, telemetry atomics
│   ├── FrameGenerator.cpp                # 450+ lines: DXGI capture worker thread, D3D11 rendering, frame pacing
│   └── FrameGenShader.h                  # Compiled HLSL bytecode & shader constant buffers for temporal blending
├── gui/
│   ├── Window.hpp                        # Win32 layered window, DXGI swap chain, D3D11 device lifecycle
│   ├── Window.cpp                        # Window proc, transparency, clickthrough toggling, resize handling
│   ├── Menu.hpp                          # ImGui menu class, tab enumerations, HUD and banner definitions
│   └── Menu.cpp                          # 631 lines: ImGui styling, tabs rendering, controls, HUD drawing
├── assets/
│   └── fonts/
│       ├── Icons.h                       # Icon font glyph mappings
│       └── WeaponIcons.h                 # Weapon icon definitions
└── external/
    └── imgui/                            # Dear ImGui v1.89+ core files + DX11 and Win32 backends
```

### 2.2 Deep Dive into Existing Components

#### 1. `src/main.cpp`
- **Execution Flow**:
  1. Sets console UTF-8 output (`SetConsoleOutputCP(CP_UTF8)`).
  2. Queries `Optimizer::Get().GetHardwareInfo()` and initializes basic 1 ms timer (`timeBeginPeriod(1)`).
  3. Creates layered topmost transparent window (`Window::SpawnWindow()`), initializes D3D11 device and swap chain (`Window::CreateDevice()`), sets up ImGui (`Window::CreateImGui()`), initializes menu (`Menu::Init()`).
  4. Configures a high-resolution waitable timer (`CreateWaitableTimerExW` with `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`) to achieve sub-millisecond frame pacing (~8.33 ms interval for 120 FPS target) keeping CPU overhead $< 1.5\%$.
  5. Runs the event loop: polls `VK_INSERT` and `VK_RSHIFT` (strictly ignoring `VK_LSHIFT` to prevent walk-key conflicts in CS2), checks `VK_END` for clean exit, invokes `Window::StartRender()`, renders HUD (`Menu::RenderHUD()`), renders menu when open (`Menu::Render()`), and finalizes frame presentation (`Window::EndRender()`).
  6. On exit: cleans up ImGui, releases D3D11 device, destroys window, and resets multimedia timer (`timeEndPeriod(1)`).

#### 2. `src/core/Optimizer.hpp` and `src/core/Optimizer.cpp`
- **State Pattern**: Implemented as a Singleton (`Optimizer::Get()`).
- **Telemetry & Hardware Detection**:
  - `DetectCpu()`: Uses `__cpuid` (leaves `0x80000002`–`0x80000004`) to read CPU brand string, detects Intel Hybrid architectures (12th/13th/14th Gen) and AMD Ryzen processors.
  - `DetectGpu()`: Uses DXGI adapter enumeration (`CreateDXGIFactory`, `EnumAdapters`) to extract GPU description, vendor ID, and device ID.
  - `RefreshHardwareInfo()`: Tracks RAM availability via `GlobalMemoryStatusEx`, display resolution via `EnumDisplaySettingsA`, and checks if `cs2.exe` is running via `CreateToolhelp32Snapshot`.
- **Steam & CS2 Discovery**:
  - Finds Steam path from `HKCU\Software\Valve\Steam\SteamPath` and `HKLM\SOFTWARE\WOW6432Node\Valve\Steam\InstallPath`.
  - Parses `libraryfolders.vdf` to discover all Steam library folders.
  - Scans `Steam\userdata\<SteamID>\730\local\cfg\cs2_video.txt` across all accounts.
- **Config & Resolution Engine**:
  - `ApplyKeyValuesSettings()`: Robust regex-based Valve KeyValues format reader/writer. Creates `.bak` golden master backups, clears read-only attributes, inserts default root container if missing, and commits changes atomically via temporary files (`.tmp` + `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`).
  - `ApplyResolutionPreset()`: Implements Native, Competitive 4:3 (1280x960), Extreme Boost (1080x950), and Potato 720p (1024x768). Configures borderless windowing, disables HDR tonemapping (`videocfg_hdr_detail "-1"`), disables dynamic shadows and AO, enables CMAA2 and FSR Quality.
  - `SetExtremeLOD()`: Enforces minimum texture mipmaps in `cs2_video.txt`, writes engine convars (`r_lod 2`, `r_rootlod 2`, `r_player_visibility_mode 0`) to `cs2_fps_boost.cfg`, and sets driver registry `TextureLODBias = 3` and `MipMapDetail = 0` (100% `sv_pure 1` compliant, 0% `.vpk` modification).
  - `RestoreDefaultConfig()` / `RestoreVideoSettings()`: Atomic restore from `.bak` files, cleanup of boost configs, registry reset.
- **System Tweaks (Current Baseline)**:
  - `ApplyProcessPriority()`: Calls `OpenProcess(PROCESS_SET_INFORMATION, FALSE, cs2_pid)` and sets `HIGH_PRIORITY_CLASS`.
  - `SetIfeoPriority()`: Sets `CpuPriorityClass = 3` in `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\cs2.exe\PerfOptions`.
  - `ClearShaderCache()`: Clears DirectX (`D3DSCache`), Intel (`ShaderCache`), NVIDIA (`DXCache`), AMD (`DxCache`), and Steam (`shadercache/730`).
  - `CleanStandbyRAM()`: Calls `SetProcessWorkingSetSize(hProc, -1, -1)` on non-excluded processes, explicitly excluding `csrss.exe`, `dwm.exe`, `explorer.exe`, mouse drivers, and `cs2.exe`.

#### 3. `src/framegen/FrameGenerator.hpp` and `src/framegen/FrameGenerator.cpp`
- **Capture Engine**: `IDXGIOutputDuplication` provides zero-CPU VRAM texture capture.
- **Texture Ring**: Two 2D textures (`m_ringTextures[0]`, `m_ringTextures[1]`) with SRVs. Zero CPU copy.
- **HLSL Interp Shader**: Optical flow estimation, luminance gradient blending, photometric consistency check.
- **Threading Model**: Dedicated capture worker thread (`m_captureThread`), mutex synchronization on texture handoff, lock-free atomics for telemetry metrics (`m_baseFps`, `m_genFps`, `m_frametimeMs`, `m_cpuUsagePercent`).
- **Overhead**: Empirically verified at $< 1.5\%$ CPU load.

#### 4. `src/gui/Window.hpp` / `Window.cpp` and `src/gui/Menu.hpp` / `Menu.cpp`
- **Overlay Window**: Topmost borderless layered window (`WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT`), supporting dynamic toggle of clickthrough (`WS_EX_TRANSPARENT`) when menu opens/closes.
- **Direct3D 11 Device**: Standard DXGI swap chain, backbuffer RTV, blend states configured for alpha transparency.
- **UI Architecture**: ImGui tab-based navigation (`QUICK_BOOST`, `CONFIG`, `CLEANER`, `LATENCY`, `SAFETY`).
- **HUD Counter**: High-precision rendering in top-left (within $210 \times 82$ px box at offset $(16, 16)$), showing Base FPS, Generated FPS, and Frametime ms calculated via high-precision QPC.

---

## 3. Build System & MSBuild Configuration Audit

### 3.1 Solution & Project Properties

Inspection of `cs2-optimizer.sln` and `cs2-optimizer.vcxproj`:
- **Format Version**: Microsoft Visual Studio Solution File 12.00, Visual Studio 2022 (v17.0).
- **Project GUID**: `{A8B2C3D4-E5F6-4A1B-9C8D-0E1F2A3B4C5D}`.
- **Target Architecture**: Strictly `x64` (`Debug|x64`, `Release|x64`). 32-bit (x86) is intentionally omitted since CS2 is a 64-bit native binary (`cs2.exe`).
- **Platform Toolset**: `v143` (MSVC compiler version 14.44.35207).
- **Windows SDK**: `10.0` (`<WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>`).
- **C++ Standard**: `stdcpp20` (`<LanguageStandard>stdcpp20</LanguageStandard>`). Provides `<filesystem>`, `<chrono>`, `<thread>`, atomic types, concepts, and standard library utilities.
- **Character Set**: `Unicode` (`<CharacterSet>Unicode</CharacterSet>`).
- **Compiler Flags**:
  - `Debug`: `<Optimization>Disabled</Optimization>`, `<SDLCheck>true</SDLCheck>`, `<WarningLevel>Level3</WarningLevel>`, `<ConformanceMode>true</ConformanceMode>`, Preprocessor: `_DEBUG;_CONSOLE`.
  - `Release`: `<Optimization>MaxSpeed</Optimization>`, `<FunctionLevelLinking>true</FunctionLevelLinking>`, `<IntrinsicFunctions>true</IntrinsicFunctions>`, `<SDLCheck>true</SDLCheck>`, `<WarningLevel>Level3</WarningLevel>`, `<ConformanceMode>true</ConformanceMode>`, Preprocessor: `NDEBUG;_CONSOLE`.
- **Linker Configuration**:
  - `<SubSystem>Console</SubSystem>`: Provides standard console output for logs, hotkey reminders, and operational feedback.
  - Link-Time Code Generation (LTCG): Enabled in Release (`<WholeProgramOptimization>true</WholeProgramOptimization>`, `/OPT:REF`, `/OPT:ICF`).
  - Output Directories:
    - Binaries: `$(SolutionDir)bin\$(Configuration)\` -> `bin\Release\cs2-optimizer.exe`
    - Intermediates: `$(SolutionDir)build\$(Configuration)\` -> `build\Release\`
- **Additional Include Directories**:
  ```xml
  <AdditionalIncludeDirectories>$(ProjectDir)src;$(ProjectDir)src\external\imgui;$(ProjectDir)src\external\imgui\backends;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
  ```
- **Additional Dependencies**:
  ```xml
  <AdditionalDependencies>d3d11.lib;dxgi.lib;dwmapi.lib;winmm.lib;psapi.lib;shell32.lib;user32.lib;gdi32.lib;ole32.lib;advapi32.lib;d3dcompiler.lib;%(AdditionalDependencies)</AdditionalDependencies>
  ```

### 3.2 Verification of Build Environment

Direct compilation using MSBuild was executed:
- Command:
  ```powershell
  & "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" cs2-optimizer.sln /p:Configuration=Release /p:Platform=x64 -m
  ```
- Build Duration: ~8.79 seconds.
- Result: **0 Warnings, 0 Errors**. Exit code: `0`.
- Produced binary: `bin\Release\cs2-optimizer.exe` ($3,546,624$ bytes).

### 3.3 Linker & API Dependency Assessment for Backlog Items

Let's evaluate whether new system libraries need to be linked for R1–R6:
1. `timeBeginPeriod` / `timeEndPeriod`: Provided by `winmm.lib` (already linked).
2. `NtSetTimerResolution` / `NtQueryTimerResolution` / `NtSetSystemInformation`:
   - Reside in `ntdll.dll`.
   - While `ntdll.lib` can be linked, the most robust and standard approach in modern Windows development is **dynamic resolution via `GetProcAddress(GetModuleHandleW(L"ntdll.dll"), ...)`**.
   - **Rationale**: Dynamic resolution requires zero build property alterations, zero SDK DDK path dependencies, and allows graceful fallback to Win32 APIs if run on non-standard Windows versions.
3. `OpenProcessToken`, `LookupPrivilegeValueW`, `AdjustTokenPrivileges`: Provided by `advapi32.lib` (already linked).
4. `RegOpenKeyEx`, `RegSetValueEx`, `RegDeleteValue`, `RegCreateKeyEx`: Provided by `advapi32.lib` (already linked).
5. `EmptyWorkingSet`, `GetProcessMemoryInfo`: Provided by `psapi.lib` (already linked).
6. `GetLogicalProcessorInformationEx`, `SetProcessAffinityMask`, `SetPriorityClass`: Provided by `kernel32.lib` (default Windows runtime dependency).
7. `GetForegroundWindow`, `GetWindowThreadProcessId`: Provided by `user32.lib` (already linked).
8. Network stack registry tweaks: Standard Win32 Registry APIs via `advapi32.lib` (already linked). If network adapter GUID discovery uses `iphlpapi.lib`, we can add `iphlpapi.lib` or simply enumerate adapter GUIDs under `HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces`.

**Conclusion**: The existing linked libraries in `cs2-optimizer.vcxproj` are already **100% sufficient** for all new backlog requirements! Adding `iphlpapi.lib` can be done optionally if `GetAdaptersAddresses` is preferred over registry enumeration.

---

## 4. Architectural Integration Design for Sprint Backlog (R1–R6)

### 4.1 Structural Strategy: Subsystem Modularization vs Monolithic Bloat

Currently, `Optimizer.cpp` spans 1,334 lines and acts as a single point of modification. Adding:
- 0.5 ms timer resolution thread with window focus detection,
- CPU affinity calculation,
- RAM standby purger background loop,
- Network registry tweaks,
- Windows DWM / scheduler tweaks,
- Steam audio configuration generator,

directly into `Optimizer.cpp` would inflate it to 3,500+ lines. This creates severe merge conflicts, breaks Single Responsibility Principle, and hinders parallel implementation.

**Recommended Architectural Pattern**: **Modular Subsystem Pattern with `Optimizer` Facade**.

```
+----------------------------------------------------------------------------------------------------+
|                                         cs2-optimizer.exe                                          |
+----------------------------------------------------------------------------------------------------+
                                                  |
           +--------------------------------------+--------------------------------------+
           |                                      |                                      |
           v                                      v                                      v
  +------------------+                   +------------------+                  +-------------------+
  |   src/gui/Menu   |                   |  core/Optimizer  |                  | framegen/FrameGen |
  | - 1-Click Profile|                   |  (Central Facade)|                  | - DXGI Capture    |
  | - Dedicated Tabs |                   +------------------+                  | - 120 FPS Pacing  |
  +------------------+                            |                            +-------------------+
                                                  |
       +--------------------+---------------------+--------------------+--------------------+
       |                    |                     |                    |                    |
       v                    v                     v                    v                    v
+--------------+     +--------------+      +--------------+     +--------------+     +--------------+
| SystemTimer  |     | CpuAffinity  |      | MemoryCleaner|     | NetworkOpt   |     | WindowsTweaks|
| - 0.5ms NT   |     | - P-Core Mask|      | - Auto-ISLC  |     | - TCPNoDelay |     | - GameBar Off|
| - Focus Poll |     | - CCD0 X3D   |      | - Standby Pur|     | - AckFreq=1  |     | - Quantum 26h|
| - Auto Reset |     | - High Prio  |      | - 30s Worker |     | - MMCSS Opt  |     | - Core Unpark|
+--------------+     +--------------+      +--------------+     +--------------+     +--------------+
                                                  |
                                                  v
                                           +--------------+
                                           | ConfigGen    |
                                           | - Sub-tick   |
                                           | - Steam Audio|
                                           | - Autoexec   |
                                           +--------------+
```

### 4.2 Module-by-Module Specifications

#### Module 1: `SystemTimer` (`src/core/SystemTimer.hpp` / `src/core/SystemTimer.cpp`)
- **Requirement**: R2 (0.5 ms Timer Resolution & Dynamic Latency Management).
- **Core Functionality**:
  - Dynamically retrieves `NtSetTimerResolution` and `NtQueryTimerResolution` from `ntdll.dll`.
  - Sets timer resolution to $5000$ (in 100-nanosecond units = $0.500\text{ ms}$). Fallback: `timeBeginPeriod(1)`.
  - Background focus tracking thread (`std::thread` polling every 500 ms):
    - Obtains active foreground window: `HWND hFg = GetForegroundWindow()`.
    - Obtains process ID: `GetWindowThreadProcessId(hFg, &fgPid)`.
    - Compares `fgPid` with `hardware_info.cs2_pid`.
    - When `cs2.exe` gains focus: sets resolution to 0.5 ms.
    - When `cs2.exe` loses focus (Alt+Tab, minimized, closed): resets resolution to system default (`NtSetTimerResolution(5000, FALSE, &currRes)` and `timeEndPeriod(1)`).
- **Interface Contract**:
  ```cpp
  namespace core {
  class SystemTimer {
  public:
      static SystemTimer& Get();
      bool Initialize();
      void Shutdown();
      void SetTargetProcess(unsigned long pid);
      void SetDynamicFocusTracking(bool enabled);
      bool ForceHighResolution(bool enable);
      bool Is05msActive() const;
      double GetCurrentResolutionMs() const;
  };
  }
  ```

#### Module 2: `CpuAffinity` (`src/core/CpuAffinity.hpp` / `src/core/CpuAffinity.cpp`)
- **Requirement**: R3 (CPU Core Affinity & Priority Manager).
- **Core Functionality**:
  - Detects CPU topology via `GetLogicalProcessorInformationEx(RelationProcessorCore, ...)`.
  - **Intel Hybrid (12th–14th Gen, Core Ultra)**:
    - Identifies Performance cores (P-cores) using `EfficiencyClass > 0` or physical cores with Hyper-Threading (SMT logical thread pairs).
    - Constructs P-Core affinity bitmask (e.g., for i5-1240P: 4 P-cores / 8 threads $\to$ mask `0x00FF`).
  - **AMD Ryzen X3D (7900X3D / 7950X3D)**:
    - Identifies dual-CCD topology. CCD0 features 3D V-Cache (96 MB L3) with lowest cache latencies, whereas CCD1 lacks 3D V-Cache and incurs 70–80 ns Infinity Fabric penalty.
    - Isolates `cs2.exe` on CCD0 cores (e.g. 7950X3D: threads 0–15 $\to$ mask `0x0000FFFF`).
  - **Process Priority**:
    - Opens `cs2.exe` strictly with `PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION` (safe rights: `0x1200`).
    - Applies `SetPriorityClass(hProcess, HIGH_PRIORITY_CLASS)`.
    - Applies `SetProcessAffinityMask(hProcess, affinityMask)`.
- **Interface Contract**:
  ```cpp
  namespace core {
  class CpuAffinity {
  public:
      static CpuAffinity& Get();
      uint64_t CalculateOptimalAffinityMask(const HardwareInfo& hw);
      bool ApplyOptimizationToProcess(unsigned long pid, std::string& statusMsg);
      bool RestoreDefaultAffinity(unsigned long pid, std::string& statusMsg);
      uint64_t GetLastAppliedMask() const;
  };
  }
  ```

#### Module 3: `MemoryCleaner` (`src/core/MemoryCleaner.hpp` / `src/core/MemoryCleaner.cpp`)
- **Requirement**: R4 (RAM / Standby List Cleaner & Auto-ISLC).
- **Core Functionality**:
  - Standby List Purge:
    - Obtains `SE_PROFILE_SINGLE_PROCESS_NAME` or `SE_INCREASE_QUOTA_NAME` privilege using `OpenProcessToken` and `AdjustTokenPrivileges`.
    - Dynamically loads `NtSetSystemInformation` from `ntdll.dll`.
    - Invokes `NtSetSystemInformation(SystemMemoryListInformation, &MemoryPurgeStandbyList, sizeof(MemoryPurgeStandbyList))` where `MemoryPurgeStandbyList = 4`.
  - Working Set Flush:
    - Trims background non-critical process working sets via `SetProcessWorkingSetSize((SIZE_T)-1, (SIZE_T)-1)`.
    - Excludes `cs2.exe`, `csrss.exe`, `dwm.exe`, mouse software, and audio drivers.
  - Auto-ISLC Background Thread:
    - Runs in an asynchronous loop every 30 seconds.
    - Reads memory stats via `GlobalMemoryStatusEx`.
    - If `ullAvailPhys < 1536 * 1024 * 1024` (1.5 GB), automatically triggers clean without freezing the game.
- **Interface Contract**:
  ```cpp
  namespace core {
  class MemoryCleaner {
  public:
      static MemoryCleaner& Get();
      void StartAutoCleaner(uint32_t intervalSeconds = 30, uint64_t minFreeMb = 1536);
      void StopAutoCleaner();
      bool CleanNow(uint64_t& freedMb, std::string& statusMsg);
      bool IsAutoCleanerRunning() const;
  };
  }
  ```

#### Module 4: `NetworkOptimizer` (`src/core/NetworkOptimizer.hpp` / `src/core/NetworkOptimizer.cpp`)
- **Requirement**: R5 (Sub-Tick Network Stack Optimization).
- **Core Functionality**:
  - Disables Nagle algorithm:
    - Enumerates adapter GUID keys in `HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces\{GUID}`.
    - Sets `TcpAckFrequency = 1` (DWORD) and `TCPNoDelay = 1` (DWORD).
  - Eliminates MMCSS Network Throttling:
    - Sets `NetworkThrottlingIndex = 0xFFFFFFFF` in `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile`.
    - Sets `SystemResponsiveness = 0` in `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile`.
  - Stores backup of prior values for clean rollback.
- **Interface Contract**:
  ```cpp
  namespace core {
  class NetworkOptimizer {
  public:
      static NetworkOptimizer& Get();
      bool ApplyNetworkTweaks(std::string& statusMsg);
      bool RestoreNetworkTweaks(std::string& statusMsg);
      bool AreNetworkTweaksActive() const;
  };
  }
  ```

#### Module 5: `WindowsTweaks` (`src/core/WindowsTweaks.hpp` / `src/core/WindowsTweaks.cpp`)
- **Requirement**: R6 (Windows & DWM Microfreeze Tweaks).
- **Core Functionality**:
  - Disables `GameBarPresenceWriter.exe`:
    - Modifies `HKCU\Software\Microsoft\Windows\CurrentVersion\GameBar`: `ShowStartupPanel = 0`, `UseNexusForGameBarEnabled = 0`.
    - Configures `HKLM\SOFTWARE\Microsoft\WindowsRuntime\ActivatableClassId\Windows.Gaming.Internal.PresenceWriter` to disable presence background hooking.
  - Configures Scheduler Quantum:
    - Sets `Win32PrioritySeparation = 0x26` (38 dec $\to$ short variable foreground quantum 3:1) in `HKLM\SYSTEM\CurrentControlSet\Control\PriorityControl`.
  - Core Unparking:
    - Executes Win32 `powercfg` commands:
      `powercfg /setacvalueindex scheme_current sub_processor CPMINCORES 100`
      `powercfg /setactive scheme_current`
  - Fullscreen Optimizations:
    - Sets `~ DISABLEDXMAXIMIZEDWINDOWEDMODE` for `cs2.exe` in `HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`.
  - 1-Click System Restore: Restores all registry keys and power schemes to default.
- **Interface Contract**:
  ```cpp
  namespace core {
  class WindowsTweaks {
  public:
      static WindowsTweaks& Get();
      bool ApplyAllTweaks(std::string& statusMsg);
      bool RestoreAllTweaks(std::string& statusMsg);
      bool SetGameBarDisabled(bool disable, std::string& statusMsg);
      bool SetSchedulerQuantum(bool optimize, std::string& statusMsg);
      bool SetCoreUnparking(bool unpark, std::string& statusMsg);
      bool SetFullscreenOptimizationsDisabled(bool disable, std::string& statusMsg);
  };
  }
  ```

#### Module 6: `ConfigGenerator` (`src/core/ConfigGenerator.hpp` / `src/core/ConfigGenerator.cpp`)
- **Requirement**: R5 (Sub-Tick & Steam Audio Offloading Config).
- **Core Functionality**:
  - Generates comprehensive `cs2_fps_boost.cfg` with:
    - Sub-Tick networking: `rate "1000000"`, `cl_net_buffer_ticks "0"`, `engine_low_latency_sleep_after_client_tick "true"`.
    - Steam Audio optimization: `snd_headphone_eq "1"`, `snd_steamaudio_enable_perspective_correction "0"`, `snd_spatialize_lerp "0"`, `snd_mixahead "0.011"`, `voice_always_sample_mic "false"`.
    - Potato/LOD parameters (conditional based on active profile).
  - Handles `autoexec.cfg` binding and verification.
  - Generates Steam launch options (`-novid -high` + smart `-threads`).
- **Interface Contract**:
  ```cpp
  namespace core {
  enum class ProfileType {
      TOURNAMENT_ZERO_LATENCY,
      EXTREME_POTATO_BOOST
  };

  class ConfigGenerator {
  public:
      static ConfigGenerator& Get();
      bool GenerateBoostConfig(ProfileType profile, const std::string& cfgDir, std::string& statusMsg);
      std::string GetLaunchOptionsForProfile(ProfileType profile, const HardwareInfo& hw);
  };
  }
  ```

#### Module 7: GUI Profile Split & Unified Facade (`Menu.cpp` & `Optimizer.cpp`)
- **Quick Boost Tab**:
  - Adds two prominent 1-click profile buttons:
    1. **«Турнир / Киберспорт (Zero Latency)»**:
       - 1280x960 4:3 stretched or Native resolution.
       - Clean textures (Extreme LOD OFF).
       - Frame Generation OFF.
       - 0.5 ms Dynamic Timer ON.
       - P-Core / CCD0 Affinity ON, High Priority ON.
       - Sub-tick CFG & Crisp Audio CFG.
    2. **«Экстремальный FPS (Potato Boost)»**:
       - 1080x950 or 1024x768 stretched.
       - Extreme LOD (potato textures) ON.
       - FSR Quality/Performance ON.
       - Frame Generation ON (x2/x3).
       - Standby RAM cleaner ON.
  - Dedicated **«1-Click Restore to Defaults»** button reverting all registry, power, video, and config tweaks.
- **Dedicated Tabs**:
  - `QUICK_BOOST`: 1-Click Profile selector & primary toggles.
  - `CONFIG`: CS2 CFG, Steam launch options, Steam Audio settings.
  - `NETWORK`: Nagle algorithm, MMCSS throttling, Sub-tick buffer ticks.
  - `LATENCY`: Dynamic 0.5 ms timer, CPU P-core/CCD0 affinity, process priority.
  - `WINDOWS`: GameBar, Win32PrioritySeparation, Core unparking, Fullscreen optimizations.
  - `CLEANER`: Shader cache cleaner, Auto-ISLC Standby RAM purger.
  - `SAFETY`: VAC & Faceit AC compliance transparency report.

---

## 5. Proposed File Structure & `vcxproj` Changes

### 5.1 Updated Codebase Tree

```
cs2-optimizer/
├── cs2-optimizer.sln
├── cs2-optimizer.vcxproj               <-- Add new .cpp and .hpp files to ItemGroups
├── src/
│   ├── main.cpp
│   ├── core/
│   │   ├── Optimizer.hpp               <-- Central Facade
│   │   ├── Optimizer.cpp
│   │   ├── SystemTimer.hpp             <-- NEW: 0.5ms NtSetTimerResolution & Focus
│   │   ├── SystemTimer.cpp             <-- NEW
│   │   ├── CpuAffinity.hpp             <-- NEW: P-Cores & Ryzen X3D CCD0 Mask
│   │   ├── CpuAffinity.cpp             <-- NEW
│   │   ├── MemoryCleaner.hpp           <-- NEW: Auto-ISLC 30s Standby RAM Purger
│   │   ├── MemoryCleaner.cpp           <-- NEW
│   │   ├── NetworkOptimizer.hpp        <-- NEW: Nagle & MMCSS Registry Tweaks
│   │   ├── NetworkOptimizer.cpp        <-- NEW
│   │   ├── WindowsTweaks.hpp           <-- NEW: GameBar, DWM, Quantum, Core Unpark
│   │   ├── WindowsTweaks.cpp           <-- NEW
│   │   ├── ConfigGenerator.hpp         <-- NEW: Sub-Tick, Steam Audio, Autoexec
│   │   └── ConfigGenerator.cpp         <-- NEW
│   ├── framegen/
│   │   ├── FrameGenerator.hpp
│   │   ├── FrameGenerator.cpp
│   │   └── FrameGenShader.h
│   ├── gui/
│   │   ├── Window.hpp
│   │   ├── Window.cpp
│   │   ├── Menu.hpp                    <-- Add new tabs (NETWORK, WINDOWS, etc.)
│   │   └── Menu.cpp                    <-- Add 1-Click Profiles & new UI panels
│   ├── assets/
│   │   └── fonts/
│   └── external/
│       └── imgui/
└── tests/
    └── e2e/
        ├── run_tests.bat
        ├── run_tests.py
        ├── test_common.py
        ├── test_tier1_feature.py
        ├── test_tier2_boundary.py
        ├── test_tier3_pairwise.py
        ├── test_tier4_realworld.py
        ├── test_tier5_sprint_backlog.py <-- NEW: Dedicated backlog test suite
        └── test_challenger2_ac_svpure.py
```

### 5.2 Required Modifications to `cs2-optimizer.vcxproj`

The project file uses explicit ItemGroup inclusion. The following elements must be inserted:

#### `<ItemGroup>` for Source Files (`.cpp`):
```xml
    <ClCompile Include="src\core\SystemTimer.cpp" />
    <ClCompile Include="src\core\CpuAffinity.cpp" />
    <ClCompile Include="src\core\MemoryCleaner.cpp" />
    <ClCompile Include="src\core\NetworkOptimizer.cpp" />
    <ClCompile Include="src\core\WindowsTweaks.cpp" />
    <ClCompile Include="src\core\ConfigGenerator.cpp" />
```

#### `<ItemGroup>` for Header Files (`.hpp`):
```xml
    <ClInclude Include="src\core\SystemTimer.hpp" />
    <ClInclude Include="src\core\CpuAffinity.hpp" />
    <ClInclude Include="src\core\MemoryCleaner.hpp" />
    <ClInclude Include="src\core\NetworkOptimizer.hpp" />
    <ClInclude Include="src\core\WindowsTweaks.hpp" />
    <ClInclude Include="src\core\ConfigGenerator.hpp" />
```

No modification to `<AdditionalDependencies>` is strictly mandatory, because all needed symbols are provided by `advapi32.lib`, `kernel32.lib`, `user32.lib`, `winmm.lib`, `psapi.lib`, and dynamic loading of `ntdll.dll`.

---

## 6. VAC & Anti-Cheat Safety Assurance Blueprint

To satisfy Sentinel and challenger empirical audits (`test_challenger2_ac_svpure.py`):

1. **PE Import Table Cleanliness**:
   - Zero static or dynamic imports of `ReadProcessMemory`, `WriteProcessMemory`, `VirtualAllocEx`, `VirtualProtectEx`, `CreateRemoteThread`, `NtCreateThreadEx`, `SetWindowsHookEx`.
2. **OpenProcess Desired Access Rights Mask**:
   - For `SetPriorityClass` and `SetProcessAffinityMask`:
     `HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);`
     (`dwDesiredAccess = 0x0200 | 0x1000 = 0x1200`).
   - Strictly avoid `PROCESS_VM_READ` (0x0010), `PROCESS_VM_WRITE` (0x0020), `PROCESS_VM_OPERATION` (0x0008), `PROCESS_CREATE_THREAD` (0x0002), `PROCESS_DUP_HANDLE` (0x0040), and `PROCESS_ALL_ACCESS` (0x1FFFFF).
3. **Zero Game File Tampering**:
   - Zero reads/writes to `game/csgo/*.vpk`.
   - All potato LOD settings are applied via `cs2_video.txt` and `cs2_fps_boost.cfg`.

---

## 7. Implementation Roadmap & Builder Assignment Guidance

Based on this architecture, the implementation can be organized into 4 clean parallel/sequential tracks for the builders:

| Track | Modules | Scope | Dependencies |
|-------|---------|-------|-------------|
| **Track A** | `SystemTimer`, `CpuAffinity` | Dynamic 0.5 ms timer, window focus detection, Intel P-core / AMD CCD0 affinity & priority | None |
| **Track B** | `MemoryCleaner`, `NetworkOptimizer` | Auto-ISLC 30s background purger, Nagle TCPNoDelay/TcpAckFrequency, MMCSS registry | None |
| **Track C** | `WindowsTweaks`, `ConfigGenerator` | GameBar, Win32PrioritySeparation 0x26, powercfg core unpark, Sub-tick + Steam Audio CFG | None |
| **Track D** | `Optimizer` Facade, `Menu.cpp`, `test_tier5` | 1-Click Tournament vs Potato profile switching, UI tabs, Tier 5 tests | Tracks A, B, C |

---
*End of Architecture & Build Survey Report.*
