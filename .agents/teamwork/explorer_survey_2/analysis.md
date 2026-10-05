# Comprehensive Test Infrastructure & Verification Analysis
**Agent**: Explorer Survey 2 (`explorer_survey_2`) — Test Infrastructure Explorer  
**Mission**: Autonomous Night Sprint — Survey & Test Harness Investigation  
**Date**: 2026-10-05T19:28:00Z  
**Project Root**: `C:\Users\User\Desktop\Projects\cs2-optimizer`  

---

## 1. Executive Summary & Verification State

An exhaustive audit of the test harness, test runners, native verification binaries, and repository integrity was conducted.

### Key Metrics:
- **Total Existing Tests**: **188 Tests** (183 Python E2E tests across Tiers 1–4 + 5 Native x64 C++ tests).
- **Current Test Status**: **100% PASS** (188 passed, 0 failed, 0 errors, 0 skipped).
- **Execution Speed**: **2.916 seconds** total suite execution time.
- **Master Test Runner**: `tests\e2e\run_tests.bat` (wraps `python tests/e2e/run_tests.py`).
- **Reporting Artifact**: `tests\e2e\test_run_report.json` (machine-readable, per-test duration, status, and error logs).
- **Git Baseline**: Commit `a6946b2` (`chore: initial baseline commit for cs2-optimizer`) on branch `master`. Working tree clean of uncommitted production code.
- **MSBuild Toolchain**: Visual Studio 2022 Community (`v143`, C++20, x64) compiles `bin\Release\cs2-optimizer.exe` with **0 errors and 0 warnings**.

---

## 2. Test Harness Layout & Architecture

The test infrastructure is located under `tests/e2e/` and adopts an **opaque-box, multi-tier verification model**:

```
tests/
└── e2e/
    ├── run_tests.bat              # Standalone batch runner (CLI entry point, exit code contract)
    ├── run_tests.py               # Test orchestrator, discovery engine & JSON reporter
    ├── test_common.py             # Shared fixtures, KeyValues parser, PE parser, sandbox lifecycle
    ├── test_tier1_feature.py      # Tier 1: Feature Coverage (75 tests, 5 tests * 15 features)
    ├── test_tier2_boundary.py     # Tier 2: Boundary & Corner Cases (75 tests, 5 tests * 15 features)
    ├── test_tier3_pairwise.py     # Tier 3: Cross-Feature Combinations & Pairwise (25 tests)
    ├── test_tier4_realworld.py    # Tier 4: Real-World Scenarios & Security Audits (8 tests)
    ├── test_harness_cxx.cpp       # Native C++ Verification Harness (Direct3D 11, DXGI, QPC, Timer)
    ├── test_harness_cxx.exe       # Precompiled 64-bit verification binary (5 native tests)
    ├── challenger_stress_suite.py # Empirical boundary and stress benchmark suite (8 stress tests)
    ├── test_challenger2_ac_svpure.py # Specialized Anti-Cheat disassembly & VPK tamper validator
    ├── test_deadlock_repro.cpp    # Concurrency ABBA lock stress harness
    ├── test_deadlock_repro.exe    # Compiled concurrency validation binary
    ├── test_run_report.json       # Generated machine-readable run report
    └── fixtures/                  # Isolated mock data
        ├── sample_cs2_video_stock.txt
        ├── sample_cs2_video_corrupt.txt
        ├── sample_cs2_video_readonly.txt
        ├── sample_libraryfolders.vdf
        └── mock_game_dir/
            └── game/csgo/pak01_dir.vpk
```

---

## 3. Inventory & Breakdown of the 188 Existing Tests

The exact breakdown of all 188 tests executed by `run_tests.py` is structured as follows:

### 3.1 Tier 1: Feature Coverage (`test_tier1_feature.py`) — 75 Tests
Contains exactly 5 isolated happy-path tests for each of the 15 inventoried features (F1 to F15):
- **F1: Steam & Active Account Discovery** (5 tests):
  - `test_f1_01_registry_steampath_format`: Normalization of SteamPath with backslashes.
  - `test_f1_02_active_user_dword_parsing`: 32-bit DWORD conversion to decimal folder ID.
  - `test_f1_03_cs2_video_file_discovery_for_active_user`: Locating `730/local/cfg/cs2_video.txt`.
  - `test_f1_04_multi_account_enumeration`: Discovering multiple Steam user accounts.
  - `test_f1_05_libraryfolders_vdf_parsing`: Parsing `libraryfolders.vdf` for game install path.
- **F2: Custom Resolution 1080x950** (5 tests):
  - `test_f2_01_defaultres_width_1080` to `test_f2_05_nowindowborder_1`: Verification of `setting.defaultres "1080"`, `setting.defaultresheight "950"`, `setting.fullscreen "0"`, `setting.coop_fullscreen "1"`, `setting.nowindowborder "1"`.
- **F3: Complete Lighting / HDR Bypass** (5 tests):
  - `test_f3_01_videocfg_hdr_detail_minus_one` to `test_f3_05_shadow_quality_zero`: Disabling HDR passes (`videocfg_hdr_detail "-1"`), dynamic shadows, AO, and shadow quality.
- **F4: FSR & CMAA2 Upscaling** (5 tests):
  - `test_f4_01_fsr_detail_quality_mode` to `test_f4_05_r_csgo_cmaa_enable_one`: FSR detail set to 2 (Quality), CMAA2 enabled, MSAA set to 0.
- **F5: Safe Potato / Extreme LOD Bias Profile** (5 tests):
  - `test_f5_01_gpu_mem_level_zero` to `test_f5_05_vpk_hash_unmodified_under_potato_lod`: Texture detail 0, GPU mem level 0, Autoconfig 2, and zero VPK modification.
- **F6: Config Backup & Restore** (5 tests):
  - `test_f6_01_backup_file_creation` to `test_f6_05_backup_overwrites_prevented`: Verifying `.bak` file creation, byte integrity, and restoration.
- **F7: DXGI Desktop Duplication Capture** (5 tests):
  - `test_f7_01_dxgi_1_2_interface_query` to `test_f7_05_dxgi_swap_chain_desc_flags`: Interface query, surface formats (`B8G8R8A8_UNORM`), buffer descriptors.
- **F8: Double-Buffer Ring & Latency Pacing** (5 tests):
  - `test_f8_01_ring_buffer_depth_is_two` to `test_f8_05_frame_pacing_latency_cap`: Buffer ring size, index rotation, and $\le 1$ frame latency bound.
- **F9: HLSL Adaptive Temporal Interpolation Shader** (5 tests):
  - `test_f9_01_shader_blend_weight_midpoint` to `test_f9_05_shader_motion_threshold_clamp`: Pixel blend calculations, motion threshold bounds.
- **F10: Hardware Cursor & UI Exclusion Mask** (5 tests):
  - `test_f10_01_dxgi_pointer_shape_type_constants` to `test_f10_05_cursor_visibility_toggle`: DXGI cursor isolation, coordinates, and anti-ghosting.
- **F11: CPU Overhead Optimization (<7%)** (5 tests):
  - `test_f11_01_time_begin_period_1ms` to `test_f11_05_worker_thread_sleep_backoff`: Timer resolution, empirical load measurement, lock-free telemetry.
- **F12: Menu UI Controls (RSHIFT / INSERT)** (5 tests):
  - `test_f12_01_vk_insert_toggle` to `test_f12_05_menu_dimensions_and_position`: Virtual key code mapping, window clickthrough toggle, ImGui theme colors.
- **F13: Compact HUD FPS & Frametime Counter** (5 tests):
  - `test_f13_01_frametime_calculation_from_qpc` to `test_f13_05_hud_color_coding_thresholds`: QPC delta math, rolling average, FPS multiplier.
- **F14: Clean Release x64 MSBuild Compilation** (5 tests):
  - `test_f14_01_solution_file_exists` to `test_f14_05_zero_forbidden_apis_in_pe_import`: Solution/vcxproj verification, binary PE import clean pass.
- **F15: Complete 100% E2E Verification Pass** (5 tests):
  - `test_f15_01_full_test_suite_runner_script_exists` to `test_f15_05_test_report_json_schema`: Runner scripts, zero test skips, JSON report schema.

### 3.2 Tier 2: Boundary & Corner Cases (`test_tier2_boundary.py`) — 75 Tests
Contains exactly 5 boundary and adversarial tests for each of the 15 features:
- Missing registry paths and graceful fallback (`test_t2_f1_01`).
- ActiveUser DWORD = 0 / logged out (`test_t2_f1_02`).
- Corrupted `cs2_video.txt` with unclosed quotes or syntax errors (`test_t2_f1_04`, `test_t2_f2_04`).
- Read-only file attributes and permissions handling (`test_t2_f6_01`).
- Extreme and negative resolutions clamping (`test_t2_f2_01` to `test_t2_f2_03`).
- Divide-by-zero guards in frametime math (`test_t2_f13_01`).
- Rapid hotkey spamming and thread race conditions (`test_t2_f12_03`).
- DXGI device lost and reset handling (`test_t2_f7_01`).

### 3.3 Tier 3: Cross-Feature Combinations & Pairwise Matrix (`test_tier3_pairwise.py`) — 25 Tests
Validates interaction states across features:
- `T3.COMB.1`: Extreme LOD + FrameGen active simultaneously.
- `T3.COMB.2`: 1080x950 resolution applied while FrameGen is presenting.
- `T3.COMB.3`: Config restore while CS2 process is active.
- `T3.COMB.4`: Multiplier switching (x2 <-> x3) with Extreme LOD.
- `T3.COMB.5`: Menu toggle while HUD FPS counter is rendering.
- `T3.COMB.6`: Multimedia timer under CPU load.
- `T3.COMB.7`: FSR 2 + HDR bypass combined.
- `T3.COMB.8`: Custom resolution + CMAA2 anti-aliasing.
- `T3.COMB.9`: Full boost applied then selective LOD toggle.
- `T3.COMB.10`: Extreme LOD + hardware cursor exclusion.
- `T3.COMB.11`: FrameGen x3 + HDR bypass.
- `T3.COMB.12`: Double buffer ring adaptation across viewport changes.
- `T3.COMB.13`: HUD counter with timer disabled.
- `T3.COMB.14`: IFEO priority persistence + live process priority.
- `T3.COMB.15`: Shader cache purge with boost config installed.
- `T3.COMB.16`: Standby RAM cleaning with FrameGen active.
- `T3.COMB.17` to `T3.COMB.24`: Orthogonal array test vectors (Vectors 1–8).
- `T3.COMB.25`: Sequential state transitions through all orthogonal states.

### 3.4 Tier 4: Real-World Scenarios (`test_tier4_realworld.py`) — 8 Tests
Mission-critical end-to-end integration and security certifications:
- **Scenario 4.1**: Full application of 1080x950 custom resolution and graphics profile.
- **Scenario 4.2**: `sv_pure 1` compliance: Game VPK archive hash remains byte-exact SHA-256 match before and after optimization.
- **Scenario 4.3**: Faceit Anti-Cheat safety: Release binary contains **zero** forbidden memory APIs (`WriteProcessMemory`, `ReadProcessMemory`, `VirtualAllocEx`, `CreateRemoteThread`, `SetWindowsHookEx`).
- **Scenario 4.4**: Process handle security: `OpenProcess` desired access checked against `FORBIDDEN_PROCESS_RIGHTS_MASK`.
- **Scenario 4.5**: Empirical CPU overhead verification: `< 7%` CPU utilization under active pacing.
- **Scenario 4.6**: High-precision HUD frametime and FPS calculation using QPC.
- **Scenario 4.7**: Full user lifecycle session: Backup -> Full Boost -> Restore Defaults.
- **Scenario 4.8**: Sub-tick latency config file verification.

### 3.5 Native C++ Verification Harness (`test_harness_cxx.cpp` / `.exe`) — 5 Tests
Direct native Windows API verification compiled to standalone x64 binary:
1. `timeBeginPeriod(1)` multimedia timer success.
2. `QueryPerformanceCounter` & `QueryPerformanceFrequency` calibration.
3. Direct3D 11 hardware device creation (Feature Level 0xb000).
4. `IDXGIOutput1` desktop duplication interface query support.
5. Process isolation integrity (0% external hooks, self-containment).

---

## 4. Test Runner Mechanics & Execution Pipeline

### 4.1 CLI Entry Point: `run_tests.bat`
```bat
@echo off
python "%~dp0run_tests.py" %*
if errorlevel 1 (
    echo [FAIL] E2E test suite encountered errors.
    exit /b 1
) else (
    echo [PASS] All E2E test suites passed successfully!
    exit /b 0
)
```
- Guarantees strict exit code contract: `0` on 100% pass, `1` on any failure.

### 4.2 Orchestrator: `run_tests.py`
1. **Dynamic Discovery**:
   ```python
   loader = unittest.TestLoader()
   suite = unittest.TestSuite()
   suite.addTests(loader.discover(start_dir=str(TESTS_DIR), pattern="test_tier*.py"))
   ```
   Uses pattern `test_tier*.py`. Any new file in `tests/e2e/` matching `test_tier*.py` is automatically registered and executed.
2. **Result Class (`DetailedTestResult`)**:
   Tracks per-test start/end times in milliseconds, status (`PASS`, `FAIL`, `ERROR`, `SKIP`), and traceback strings.
3. **Native C++ Execution**:
   Executes `test_harness_cxx.exe` via `subprocess.run()`, checks return code (`0`), and appends 5 native test results into the report.
4. **Machine-Readable Report (`test_run_report.json`)**:
   Outputs comprehensive JSON containing timestamp, total tests, passed, failed, duration, and detailed test records array.

---

## 5. Verification Mechanisms & Test Methodology

| Verification Pillar | Technical Mechanism | Implementation in Test Suite |
|---|---|---|
| **Filesystem Sandboxing** | `tempfile.mkdtemp` + directory synthesis | `create_isolated_steam_sandbox()` creates fake Steam userdata and CS2 game directories with mock `cs2_video.txt` and `pak01_dir.vpk`. Restored and wiped via `cleanup_isolated_sandbox()`. |
| **Valve KeyValues Engine** | Regex-based parser & synth | `parse_keyvalues()` and `format_keyvalues()` parse and emit authentic Valve KeyValues syntax with comment and whitespace tolerance. |
| **PE Header & IAT Inspection** | Direct binary parsing without execution | `get_pe_imported_functions()` parses DOS header, COFF header, Optional Header (PE32+ 64-bit), and Import Directory RVA/thunk arrays to extract all imported symbols from external DLLs. |
| **Anti-Cheat Whitelist/Blacklist** | Bitwise masking & symbol set intersections | Cross-checks binary imports against `FORBIDDEN_AC_APIS` and checks `OpenProcess` flags against `FORBIDDEN_PROCESS_RIGHTS_MASK` (0x0010 \| 0x0020 \| 0x0008). |
| **Game Asset Integrity (`sv_pure 1`)** | SHA-256 cryptographic hashing | Computes initial SHA-256 of all `.vpk` files, executes full optimization routines, and verifies final hash is 100% byte-for-byte identical. |
| **Empirical CPU Profiling** | `psutil` sampling over execution intervals | Launches `cs2-optimizer.exe`, samples normalized CPU percentage across intervals, and asserts average and peak load $< 7.0\%$. |

---

## 6. Sprint Backlog Testing Requirements (R1 – R6)

To validate the night sprint tasks defined in `TODO_QUEUE.md` and `ORIGINAL_REQUEST.md`, new test coverage must be designed for each backlog area:

### 6.1 R1: VAC Safety Audit & Zero-Injection Architecture
- **Requirements**:
  - Zero memory manipulation (`WriteProcessMemory`, `ReadProcessMemory`, `VirtualAllocEx`, `VirtualProtectEx`, `CreateRemoteThread`).
  - Safe `OpenProcess` access rights only (`PROCESS_SET_INFORMATION` = 0x0200, `PROCESS_SET_QUOTA` = 0x0100, `PROCESS_QUERY_LIMITED_INFORMATION` = 0x1000).
  - 100% `sv_pure 1` compliance (0 bytes touched in `.vpk` or game assets).
  - 100% rollback capability for all applied registry keys and configuration files.
- **Required New Test Coverage**:
  - Full codebase source AST/regex audit ensuring no forbidden Win32 APIs exist in any `.cpp` or `.hpp` file.
  - Release binary PE import audit verifying zero forbidden imports.
  - VPK SHA-256 stability test across all optimization cycles.
  - Reversibility snapshot test: snapshot system/config state -> apply all tweaks -> restore defaults -> assert state matches pre-optimization snapshot.

### 6.2 R2: Windows 0.5 ms Timer Resolution & Dynamic Latency Management
- **Requirements**:
  - Switching Windows system timer resolution to 0.5 ms (`NtSetTimerResolution` / `timeBeginPeriod`).
  - Dynamic focus tracking: activate 0.5 ms resolution when `cs2.exe` is foreground window (`GetForegroundWindow()`), automatically revert to OS default upon focus loss (Alt+Tab) or game exit.
- **Required New Test Coverage**:
  - Unit test verifying timer resolution API invocation (`NtSetTimerResolution` / `timeBeginPeriod`).
  - State machine test for window focus transitions:
    - Foreground is CS2 -> timer active (0.5 ms).
    - Foreground is another window (Alt+Tab) -> timer reverts to default.
    - CS2 process terminates -> timer reverts to default.
  - Microsecond-level timing delta calibration test (QPC variance under 0.5 ms timer mode).

### 6.3 R3: CPU Core Affinity & Priority Manager (Intel Hybrid & AMD X3D)
- **Requirements**:
  - Safe CS2 process detection (`FindCs2Process`).
  - Automatic `HIGH_PRIORITY_CLASS` (0x00000080) assignment via `PROCESS_SET_INFORMATION`.
  - Topology-aware core affinity calculation:
    - Intel 12th–14th Gen Hybrid: map to P-cores only (e.g. i5-1240P with 4 P-cores / 8 threads -> affinity mask `0x00FF`), excluding E-cores.
    - AMD Ryzen X3D dual-CCD (7900X3D / 7950X3D): isolate to CCD0 with 3D V-Cache (e.g. 7950X3D mask `0x0000FFFF`, 7900X3D mask `0x00000FFF`), avoiding CCD1.
    - AMD non-X3D: omit `-threads` flag from launch options to prevent Source 2 thread contention.
- **Required New Test Coverage**:
  - Process detection unit test (mock PID and process name matching).
  - Intel Hybrid affinity bitmask calculator tests (verifying P-core vs E-core masks across 1240P, 13600K, 14700K).
  - AMD X3D CCD0 affinity bitmask calculator tests (verifying 7900X3D and 7950X3D masks).
  - Launch options generator unit test verifying `-threads` omission on AMD and correct formatting on Intel.

### 6.4 R4: RAM / Standby List Cleaner & Auto-ISLC
- **Requirements**:
  - Memory cache purge via safe Win32 API (`EmptyWorkingSet` / `SetProcessWorkingSetSize`), without touching `cs2.exe` memory or input device drivers.
  - Auto-trigger background worker: checks system memory every 30 seconds; if free RAM $< 1500\text{ MB}$, initiates purge.
  - Manual 1-click purge button.
- **Required New Test Coverage**:
  - Unit test for Standby RAM cleaner API execution and return codes.
  - Free memory threshold logic tests:
    - Free RAM $< 1500\text{ MB}$ -> purge triggered.
    - Free RAM $\ge 1500\text{ MB}$ -> purge skipped.
  - Periodic timer throttle test: verify cleaner executes at most once per 30-second window unless manually triggered.
  - Memory isolation test verifying no memory modification permissions requested on external processes.

### 6.5 R5: Sub-Tick Network Stack & Steam Audio Offloading
- **Requirements**:
  - Network registry tweaks:
    - Disable Nagle's algorithm (`TCPNoDelay = 1`, `TcpAckFrequency = 1` on active network adapters).
    - Disable MMCSS throttling (`NetworkThrottlingIndex = 0xFFFFFFFF`, `SystemResponsiveness = 0`).
  - CS2 autoexec / config additions:
    - `cl_net_buffer_ticks 0`
    - `rate 1000000`
  - Steam Audio CPU offload additions (saving up to 10% CPU):
    - `snd_steamaudio_enable_perspective_correction 0`
    - `snd_spatialize_lerp 0`
    - `snd_headphone_eq 0` (or `1` Crisp per preset)
    - `voice_always_sample_mic false`
    - Ultra-low latency audio buffer: `snd_mixahead "0.011"`
- **Required New Test Coverage**:
  - Registry configuration generation tests (verifying exact registry keys and DWORD values for TCP and MMCSS).
  - Configuration parser & generator tests (verifying generated `cs2_fps_boost.cfg` contains all required sub-tick and audio commands).
  - Rollback test verifying network registry keys and config files restore to original defaults.

### 6.6 R6: DWM / Windows Tweaks & GUI Profile Switching
- **Requirements**:
  - Windows & DWM tweaks:
    - Disable `GameBarPresenceWriter.exe` via registry.
    - Windows scheduler quantum: `Win32PrioritySeparation = 0x26` (38 dec) for 3:1 short variable quanta.
    - Core unparking: `powercfg -setacvalueindex scheme_current sub_processor CPMINCORES 100` and `powercfg -setactive scheme_current`.
    - Fullscreen optimizations disable: compatibility flag `~ DISABLEDXMAXIMIZEDWINDOWEDMODE`.
  - ImGui Profile switching in GUI:
    - Profile 1 (*«Турнир / Киберспорт (Zero Latency)»*): 1280x960 4:3 stretched or Native, clean textures, Frame Gen OFF, sub-tick CFG, High priority.
    - Profile 2 (*«Экстремальный FPS (Potato Boost)»*): 1080x950 / 1024x768, Extreme LOD (Potato textures), FSR Performance, Frame Gen ON (x2/x3).
    - 1-Click Restore: restores all registry keys, power scheme, config files, and video settings to stock defaults.
- **Required New Test Coverage**:
  - Profile state transition tests: switching between Tournament and Potato Boost updates all relevant configs, flags, and states.
  - Windows registry tweak generator & rollback tests.
  - Powercfg command verification.
  - 1-Click Restore verification: full rollback to clean stock baseline.

---

## 7. New Test Integration Blueprint

To integrate new test coverage cleanly into the existing test harness without breaking backward compatibility:

### 7.1 Proposed Architecture: Tier 5 Sprint Backlog Suite
Create `tests/e2e/test_tier5_sprint_backlog.py`.  
Because `run_tests.py` uses pattern `test_tier*.py`, **no modifications to `run_tests.py` or `run_tests.bat` are required to discover and run Tier 5!**

```
tests/e2e/test_tier5_sprint_backlog.py
├── TestTier5VacSafetyAudit (6 tests: source scan, binary IAT scan, OpenProcess flags, VPK hash, rollback)
├── TestTier5TimerResolution (5 tests: 0.5ms activation, foreground tracking state machine, restore on blur/exit)
├── TestTier5CpuAffinityAndPriority (6 tests: process detection, Intel Hybrid P-core mask, AMD X3D CCD0 mask, -threads policy)
├── TestTier5RamStandbyCleaner (5 tests: Standby list flush, <1.5GB threshold logic, 30s throttle timer, process safety)
├── TestTier5SubtickAndAudio (6 tests: TCPNoDelay, MMCSS tweaks, sub-tick CFG commands, Steam Audio convars, rollback)
└── TestTier5DwmAndProfiles (6 tests: GameBar disable, Win32PrioritySeparation, core unparking, Tournament vs Potato profile switch, 1-Click restore)
```
- **Projected New Tests**: 34 new tests.
- **Total Suite Expansion**: 188 existing + 34 new = **222 total tests**.

### 7.2 Native C++ Harness Adjustment Note
If new native C++ tests are added to `tests/e2e/test_harness_cxx.cpp`, lines 111–112 in `tests/e2e/run_tests.py` currently hardcode `+ 5`:
```python
"total_tests": result.testsRun + (5 if cxx_harness.exists() else 0),
"passed": ... + (5 if cxx_success and cxx_harness.exists() else 0),
```
If additional native C++ tests are added, `run_tests.py` should be updated to parse the actual passed/total count from `test_harness_cxx.exe` output (e.g. `Native C++ Summary: X/Y tests passed`). Keeping the Python Tier 5 approach avoids touching `run_tests.py` while providing deep, rapid, and cross-platform test coverage.

---

## 8. Git Status & Current Commit Log

- **Git Status**:
  - On branch `master`.
  - Untracked: `.agents/teamwork/explorer_survey_2/`, `.agents/teamwork/orchestrator_2/`.
  - Staged/committed: All core C++ and test files are committed in git.
- **Git Commit Log**:
  - `a6946b2 chore: initial baseline commit for cs2-optimizer`
  - Author: CS2 Optimizer Agent `<optimizer@local>`
  - Date: Mon Oct 5 23:55:45 2026 +0500

---

## 9. Conclusion & Recommendations for Builders / Workers

1. **Keep Test Execution Fast**: All 188 existing tests run in under 3.0 seconds. New tests should continue using isolated sandbox fixtures (`create_isolated_steam_sandbox()`) and mock state machines to keep the entire suite execution under 5 seconds.
2. **Never Touch `.vpk` Files**: All tests must verify that `pak01_dir.vpk` SHA-256 remains untouched throughout all optimization cycles.
3. **Strict Zero-Memory Policy**: Tests must assert that `OpenProcess` never requests `PROCESS_VM_READ` (0x0010), `PROCESS_VM_WRITE` (0x0020), `PROCESS_VM_OPERATION` (0x0008), or `PROCESS_ALL_ACCESS` (0x1FFFFF).
4. **Autonomous Execution Ready**: The test runner is fully compatible with headless Windows CLI execution via `python tests/e2e/run_tests.py` or `tests\e2e\run_tests.bat`.
