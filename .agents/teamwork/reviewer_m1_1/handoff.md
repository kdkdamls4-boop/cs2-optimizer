# Review & Handoff Report: Milestone 1 (Core Systems)

**Reviewer**: Reviewer 1 (`reviewer_m1_1`) — Reviewer & Adversarial Critic  
**Date**: 2026-10-05T20:22:00Z  
**Target Project**: `C:\Users\User\Desktop\Projects\cs2-optimizer`  
**Milestone**: Milestone 1 (Low-Level OS & Hardware Subsystems)  
**Verdict**: **APPROVE**  

---

## 1. Observation

### 1.1 Source Code Inspection
The following files were inspected line-by-line:
1. **`src/core/SystemTimer.hpp` (74 lines) & `src/core/SystemTimer.cpp` (259 lines)**:
   - Dynamic resolution of `NtSetTimerResolution` and `NtQueryTimerResolution` from `ntdll.dll` (`SystemTimer.cpp:25-37`).
   - Implementation of 0.5 ms timer resolution via `m_pfnNtSetTimerResolution(5000, TRUE, &currentResolution)` complemented by `timeBeginPeriod(1)` (`SystemTimer.cpp:79-106`).
   - Dynamic focus tracking thread (`StartDynamicFocusTracking` / `TrackingWorker` / `StopDynamicFocusTracking`) polling `GetForegroundWindow()` every 250 ms and setting/unsetting 0.5 ms resolution based on foreground state (`SystemTimer.cpp:204-256`).
   - Registry configuration for `GlobalTimerResolutionRequests = 1` in `HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\kernel` (`SystemTimer.cpp:51-77`).
   - Clean shutdown with atomic state and condition variable notify/join (`SystemTimer.cpp:43-49, 239-256`).
2. **`src/core/CpuAffinity.hpp` (48 lines) & `src/core/CpuAffinity.cpp` (277 lines)**:
   - Safe process priority elevation to `HIGH_PRIORITY_CLASS` via `OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid)` (`CpuAffinity.cpp:188-201`).
   - Topology calculation in `CalculateAffinityMask` (`CpuAffinity.cpp:139-175`):
     - Intel Hybrid detection via `GetLogicalProcessorInformationEx(RelationProcessorCore, ...)` and mapping strictly to cores with highest `EfficiencyClass` (`CpuAffinity.cpp:36-82`), with heuristic fallback for Alder Lake / Raptor Lake mobile/desktop SKUs (`CpuAffinity.cpp:152-172`).
     - AMD Dual-CCD X3D detection via `GetLogicalProcessorInformationEx(RelationCache, ...)` filtering `Level == 3` and isolating to CCD0 (`CpuAffinity.cpp:84-137`), with model heuristics for 7900X3D/7950X3D/9900X3D/9950X3D.
     - Homogeneous architectures cleanly default to full system mask (`CpuAffinity.cpp:21-34`).
   - `RestoreDefaultAffinity` safely resets process mask to full system mask (`CpuAffinity.cpp:250-274`).
3. **`src/core/MemoryCleaner.hpp` (63 lines) & `src/core/MemoryCleaner.cpp` (226 lines)**:
   - Standby List purge via dynamic `NtSetSystemInformation` (`SystemMemoryListInformation = 80`, `MemoryPurgeStandbyList = 4`) with `SeProfileSingleProcessPrivilege` and `SeIncreaseQuotaPrivilege` elevation (`MemoryCleaner.cpp:31-79`).
   - Working set trimming with strict game exclusion: `cs2.exe` along with OS critical processes (`dwm.exe`, `csrss.exe`, `explorer.exe`) and mouse software (`lghub.exe`, `razersynapse.exe`, etc.) are explicitly excluded (`MemoryCleaner.cpp:87-135`).
   - Background Auto-ISLC thread (`StartAutoCleaner` / `AutoCleanerWorker` / `StopAutoCleaner`) monitoring free physical memory every 30s against the 1.5 GB threshold (`MemoryCleaner.cpp:175-223`). Condition variable `m_autoCv.wait_for` ensures instant response on termination (`MemoryCleaner.cpp:208-219`).
4. **`src/core/Optimizer.hpp` (168 lines) & `src/core/Optimizer.cpp` (1388 lines)**:
   - Subsystem accessors exposed: `GetSystemTimer()`, `GetCpuAffinity()`, `GetMemoryCleaner()` (`Optimizer.cpp:1187-1197`).
   - Facade controls for timer resolution, focus tracking, CPU affinity, and standby RAM cleaning implemented (`Optimizer.cpp:1199-1262`).
   - Full boost integration in `PerformFullBoost` (`Optimizer.cpp:1164-1185`).
   - Clean shutdown in `~Optimizer()` (`Optimizer.cpp:47-54`).
5. **`cs2-optimizer.vcxproj` (121 lines)**:
   - All 3 new source files (`src\core\SystemTimer.cpp`, `src\core\CpuAffinity.cpp`, `src\core\MemoryCleaner.cpp`) and headers added under `<ClCompile>` and `<ClInclude>` items (`cs2-optimizer.vcxproj:93-95, 108-110`).

### 1.2 Independent Compilation Verification
Executed a full clean rebuild:
```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" cs2-optimizer.sln /p:Configuration=Release /p:Platform=x64 /t:Rebuild -m
```
Result:
- **0 errors, 0 warnings**
- Target binary successfully generated: `bin\Release\cs2-optimizer.exe`
- Duration: 26.04s

### 1.3 Independent E2E Test Suite Verification
Executed full automated test runner:
```powershell
python tests/e2e/run_tests.py
```
Result:
- 183 Python E2E unit & scenario tests passed.
- 5 Native C++ Direct3D 11 / DXGI verification tests passed.
- **Total: 188 / 188 passed, 0 failed, 0 errors, 0 skipped** (duration: 3.011s).

### 1.4 Anti-Cheat & Forensic Safety Verification
Executed anti-cheat forensic verification:
```powershell
python tests/e2e/test_challenger2_ac_svpure.py
```
Result:
- PE Import Table: 100% clean of forbidden memory/injection APIs (`WriteProcessMemory`, `CreateRemoteThread`, `VirtualAllocEx`, `SetWindowsHookEx`).
- Binary Call Site Audit: 5 direct call sites to `OpenProcess` verified in `.text`:
  - 4 call sites use `dwDesiredAccess = 0x0200` (`PROCESS_SET_INFORMATION`)
  - 1 call site uses `dwDesiredAccess = 0x1100` (`PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION`)
  - 0 call sites use memory read or write permissions (`0% PROCESS_VM_READ`, `0% PROCESS_VM_WRITE`).
- Game File Integrity: 0 modifications to `.vpk` files (100% `sv_pure 1` compliant).

---

## 2. Logic Chain

1. **Integrity & Authenticity Audit**:
   - Analyzed source code implementations against the possibility of hardcoded test results, facade shortcuts, or dummy logic.
   - All four subsystems (`SystemTimer`, `CpuAffinity`, `MemoryCleaner`, and `Optimizer`) implement genuine Win32 and Native NT system APIs (`NtSetTimerResolution`, `GetLogicalProcessorInformationEx`, `NtSetSystemInformation`, `SetPriorityClass`, `SetProcessAffinityMask`, `EmptyWorkingSet`).
   - No mock returns or test-specific hardcoding were found.
   - **Conclusion**: Zero integrity violations.

2. **Correctness & Requirement Alignment (R1–R4)**:
   - **R1 (Anti-Cheat & VAC Invariant)**: Supported by empirical disassembly inspection. Only legal non-intrusive handle rights (`0x0200` and `0x1100`) are used; zero game memory reading or writing; zero `.vpk` alterations.
   - **R2 (0.5ms Timer & Dynamic Focus)**: `NtSetTimerResolution` (5000 in 100ns units = 0.5ms) combined with registry configuration `GlobalTimerResolutionRequests = 1` and fallback `timeBeginPeriod(1)`. Dynamic foreground window tracking properly checks `GetForegroundWindow()` and automatically steps down when CS2 loses focus or closes.
   - **R3 (CPU Affinity & Priority)**: Safe `HIGH_PRIORITY_CLASS` set. P-core isolation on Intel Hybrid CPUs effectively prevents scheduling CS2 threads on low-IPC E-cores. CCD0 isolation on dual-CCD AMD Ryzen X3D prevents Infinity Fabric inter-core cross-talk latency. Homogeneous CPUs default to the full processor mask. AMD `-threads` is omitted.
   - **R4 (Memory Cleaner & Auto-ISLC)**: Native Standby List purging via NT system command 80/4 is implemented with necessary privilege elevation. Background working set trimming strictly excludes `cs2.exe`, preventing stuttering caused by game asset page faults. The 30s background monitor cleanly triggers when free RAM falls below 1.5 GB.
   - **Conclusion**: All Milestone 1 functional requirements are fully met.

3. **Concurrency, Thread Safety & Resource Management**:
   - `SystemTimer` and `MemoryCleaner` utilize atomic variables for thread state and condition variables for thread coordination (`m_trackingCv`, `m_autoCv`).
   - Thread shutdown in both classes uses condition variable notification (`notify_all()`), allowing workers to wake and exit immediately (<1ms) instead of waiting for the full polling period (250ms or 30,000ms).
   - Destructors (`~SystemTimer`, `~MemoryCleaner`, `~Optimizer`) join all background threads, preventing leaks, dangling thread objects, or `std::terminate` exceptions during teardown.
   - All opened Win32 handles (`HANDLE snap`, `HANDLE hProcess`, `HANDLE hToken`, `HKEY hKey`) have corresponding `CloseHandle`, `RegCloseKey`, or equivalent release calls on every control flow branch.
   - **Conclusion**: Concurrency and resource management are robust.

4. **Adversarial Analysis & Edge Cases**:
   - *Non-Admin Execution*: When unprivileged, NT API calls and registry writes fail gracefully, returning `false` with descriptive status messages without crashes or unhandled exceptions. Setting 0.5 ms resolution via `NtSetTimerResolution` and `timeBeginPeriod` succeeds even under non-admin accounts.
   - *High Core Counts (>64 threads)*: Bitwise shifts in `GetFullSystemAffinityMask()` explicitly guard against UB when `threads >= 64` by returning `~0ULL`.
   - *Case Sensitivity in Process Matching*: Working set exclusions in `MemoryCleaner` convert process names to lowercase using `::towlower`, guaranteeing reliable matching regardless of process executable casing.

---

## 3. Findings

### Minor Findings (Non-blocking)

1. **[Minor / Cosmetic] Decimal Mask Formatting in Status Message**:
   - **Location**: `src/core/CpuAffinity.cpp:238-239`
   - **Detail**: The status string formats `m_lastAppliedMask` using `std::to_string(m_lastAppliedMask)` prefixed with `"0x"`, e.g., `"0x255"` instead of hex `"0x00FF"`.
   - **Impact**: Purely cosmetic; does not affect the actual affinity mask applied to the OS kernel.
   - **Suggestion**: Use `std::hex` or `std::format` / `sprintf_s` with `0x%llX` for hexadecimal display in future polish passes.

2. **[Minor / Style] Process Entry Struct Consistency**:
   - **Location**: `src/core/Optimizer.cpp:1372`
   - **Detail**: `Optimizer::RefreshHardwareInfo` uses generic `PROCESSENTRY32` / `Process32First` with `_wcsicmp` rather than explicit `PROCESSENTRY32W` / `Process32FirstW` used across `SystemTimer.cpp` and `MemoryCleaner.cpp`.
   - **Impact**: Harmless because `Unicode` character set is globally defined in `cs2-optimizer.vcxproj`, but standardizing on explicit wide APIs avoids charset dependency.

---

## 4. Caveats

- Physical validation of AMD Dual-CCD X3D CPU core isolation and Intel Hybrid P-core scheduling was verified against logical topology queries and architecture calculation matrices; physical runtime execution on an actual 7950X3D host depends on the user's specific CPU hardware.
- Registry keys under `HKLM` and NT Standby List purges require administrative privileges; non-admin operation gracefully skips these without crashing.

---

## 5. Conclusion & Verdict

**Verdict**: **APPROVE**

Milestone 1 satisfies all functional, architectural, safety, and performance criteria:
- **Build Quality**: 0 errors, 0 warnings under MSBuild Release x64.
- **Test Integrity**: 188 / 188 tests passing across unit, E2E, and native C++ harnesses.
- **Anti-Cheat Safety**: 100% zero-injection architecture, safe handle access rights (`0x0200`, `0x1100`), 0% `.vpk` alteration.
- **Core Subsystems**: `SystemTimer` (0.5ms + dynamic focus tracking), `CpuAffinity` (Intel Hybrid P-core + AMD X3D CCD0 + safe priority), `MemoryCleaner` (Standby purge + safe working set flush + Auto-ISLC), and `Optimizer` facade are complete and thread-safe.

The project is ready to proceed to Milestone 2 (Network Stack & Steam Audio Offloading).

---

## 6. Verification Method

To independently reproduce this review:

1. **Rebuild Solution**:
   ```powershell
   & "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" cs2-optimizer.sln /p:Configuration=Release /p:Platform=x64 /t:Rebuild -m
   ```
   *Expected outcome*: Exit code 0, 0 warnings, 0 errors.

2. **Execute Full Test Suite**:
   ```powershell
   python tests/e2e/run_tests.py
   ```
   *Expected outcome*: 188 Total Tests Run, 188 Passed, 0 Failed.

3. **Execute Anti-Cheat Forensic Scan**:
   ```powershell
   python tests/e2e/test_challenger2_ac_svpure.py
   ```
   *Expected outcome*: Clean PE import table, 5 safe binary call sites (0x0200, 0x1100), zero .vpk modifications.
