# Forensic Integrity Audit Report: Milestone 1

**Agent**: Forensic Auditor (`auditor_m1_1`)  
**Target Project**: `C:\Users\User\Desktop\Projects\cs2-optimizer`  
**Milestone**: Milestone 1 (SystemTimer, CpuAffinity, MemoryCleaner, Optimizer Facade)  
**Integrity Mode**: `development` (per `ORIGINAL_REQUEST.md` §2026-10-05T18:58:10Z)  
**Binary Audited**: `bin\Release\cs2-optimizer.exe`  
**Verdict**: **CLEAN**

---

## 1. Observation

### 1.1 Source Code Architecture & Genuine Logic Audit
- **`src/core/SystemTimer.hpp` & `src/core/SystemTimer.cpp`**:
  - Dynamically retrieves `NtSetTimerResolution` and `NtQueryTimerResolution` from `ntdll.dll` (`SystemTimer.cpp:31-36`).
  - Implements 0.5 ms resolution requesting `DesiredResolution = 5000` (100ns units) via native NT API with Win32 `timeBeginPeriod(1)` fallback (`SystemTimer.cpp:93-106`).
  - Implements `SetGlobalTimerResolutionRequests` configuring `HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\kernel` (`SystemTimer.cpp:51-77`).
  - Implements dynamic focus tracking thread using `GetForegroundWindow()`, `GetWindowThreadProcessId`, and `CreateToolhelp32Snapshot` process table matching for `cs2.exe`, automatically dropping resolution to OS default on Alt-Tab, minimize, or termination (`SystemTimer.cpp:167-224`).
  - No dummy stubs, mock returns, or hardcoded test expectations detected.

- **`src/core/CpuAffinity.hpp` & `src/core/CpuAffinity.cpp`**:
  - Sets `HIGH_PRIORITY_CLASS` safely using legal `OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid)` without memory access rights (`CpuAffinity.cpp:193`).
  - Implements Intel Hybrid P-core topology mapping via `GetLogicalProcessorInformationEx(RelationProcessorCore, ...)` filtering for highest `EfficiencyClass` (`CpuAffinity.cpp:36-82`) with heuristic model fallback for mobile/desktop hybrid processors (e.g. i5-1240P P-core mask `0x00FF`).
  - Implements AMD Ryzen dual-CCD X3D topology detection via `GetLogicalProcessorInformationEx(RelationCache, ...)` filtering `Level == 3` L3 cache domains and model identification, pinning CS2 to CCD0 (`0x00000FFF` for 12C/24T 7900X3D/9900X3D, `0x0000FFFF` for 16C/32T 7950X3D/9950X3D) (`CpuAffinity.cpp:84-137`).
  - Pure homogeneous processors default to full system affinity mask (`CpuAffinity.cpp:173-174`).
  - AMD launch options avoid `-threads` argument.
  - Zero mock facades or dummy returns.

- **`src/core/MemoryCleaner.hpp` & `src/core/MemoryCleaner.cpp`**:
  - Implements Standby List cache purge via dynamic invocation of `NtSetSystemInformation` with `SystemMemoryListInformation = 80` and `MemoryPurgeStandbyList = 4` (`MemoryCleaner.cpp:52-79`), requiring `SeProfileSingleProcessPrivilege` and `SeIncreaseQuotaPrivilege` (`MemoryCleaner.cpp:31-50`).
  - Implements background process working set trimming via `EmptyWorkingSet` and `SetProcessWorkingSetSize` (`MemoryCleaner.cpp:81-148`) using safe process handles `OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)` (`MemoryCleaner.cpp:137`).
  - **Game Process Immunity**: `cs2.exe` is explicitly and strictly excluded from working set trims (`MemoryCleaner.cpp:88`), alongside system-critical processes (`dwm.exe`, `csrss.exe`, `explorer.exe`, etc.) and mouse driver processes.
  - Implements Auto-ISLC background monitoring thread polling every 30s; triggers purge when available physical memory falls below 1.5 GB (1536 MB) (`MemoryCleaner.cpp:175-194`).
  - Zero mock facades or dummy returns.

- **`src/core/Optimizer.hpp` & `src/core/Optimizer.cpp`**:
  - Exposes genuine subsystem accessors and facade control methods (`GetSystemTimer()`, `GetCpuAffinity()`, `GetMemoryCleaner()`, `ApplyOptimalCpuAffinity()`, `PurgeStandbyList()`, `StartAutoMemoryCleaner()`).
  - Handles process priority elevation using `OpenProcess(PROCESS_SET_INFORMATION, FALSE, hardware_info.cs2_pid)` (`Optimizer.cpp:1031`).
  - Clean lifecycle shutdown in destructor (`Optimizer.cpp:47-54`).

### 1.2 Zero-Injection & Memory Access Audit (PE Import & Disassembly)
- Executable inspected: `bin\Release\cs2-optimizer.exe` (SHA-256 verified, freshly compiled from source).
- **PE Import Directory Table Audit**:
  - Total imported DLLs: 22.
  - Total imported functions: 313.
  - **Forbidden API Check**: Scanned for `ReadProcessMemory`, `WriteProcessMemory`, `VirtualAllocEx`, `VirtualProtectEx`, `CreateRemoteThread`, `CreateRemoteThreadEx`, `NtCreateThreadEx`, `SetWindowsHookExA`, `SetWindowsHookExW`, `QueueUserAPC`, `RtlCreateUserThread`, `NtReadVirtualMemory`, `NtWriteVirtualMemory`, `ZwReadVirtualMemory`, `ZwWriteVirtualMemory`, `Toolhelp32ReadProcessMemory`, `SetThreadContext`, `GetThreadContext`, `SuspendThread`, `ResumeThread`, `OpenThread`.
  - **Result**: ZERO forbidden memory/injection APIs imported.
- **Machine Code Disassembly of `.text`**:
  - Scanned `.text` section for all direct CALL instructions to `OpenProcess` via IAT (`0x8c2c0`).
  - Exactly 5 direct CALL sites to `OpenProcess` exist in `.text`:
    - Call site #1 at VA `0x10370`: instructions `33 D2 B9 00 02 00 00` (`XOR EDX, EDX; MOV ECX, 0x0200`) -> `dwDesiredAccess = 0x0200` (`PROCESS_SET_INFORMATION`).
    - Call site #2 at VA `0x1044E`: instructions `33 D2 B9 00 02 00 00` (`XOR EDX, EDX; MOV ECX, 0x0200`) -> `dwDesiredAccess = 0x0200` (`PROCESS_SET_INFORMATION`).
    - Call site #3 at VA `0x22098`: instructions `33 D2 B9 00 02 00 00` (`XOR EDX, EDX; MOV ECX, 0x0200`) -> `dwDesiredAccess = 0x0200` (`PROCESS_SET_INFORMATION`).
    - Call site #4 at VA `0x22123`: instructions `33 D2 B9 00 02 00 00` (`XOR EDX, EDX; MOV ECX, 0x0200`) -> `dwDesiredAccess = 0x0200` (`PROCESS_SET_INFORMATION`).
    - Call site #5 at VA `0x22CEF`: instructions `33 D2 B9 00 11 00 00` (`XOR EDX, EDX; MOV ECX, 0x1100`) -> `dwDesiredAccess = 0x1100` (`PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION`).
  - Zero instances of `PROCESS_VM_READ` (`0x0010`), `PROCESS_VM_WRITE` (`0x0020`), `PROCESS_VM_OPERATION` (`0x0008`), `PROCESS_CREATE_THREAD` (`0x0002`), `PROCESS_DUP_HANDLE` (`0x0040`), or `PROCESS_ALL_ACCESS` (`0x1FFFFF` / `0x1F0FFF`).
- **Kernel Security Proof**:
  - Empirically verified via `test_challenger2_empirical_deep.py` that handles opened with `0x0200` and `0x1100` are physically rejected by the Windows NT kernel with `ERROR_ACCESS_DENIED` (5) when attempting `ReadProcessMemory`, `WriteProcessMemory`, `VirtualAllocEx`, or `VirtualProtectEx`.

### 1.3 Zero-VPK Tampering Audit (100% `sv_pure 1` Compliance)
- Grepped entire codebase for `.vpk` occurrences:
  - `src\core\Optimizer.cpp:511`: comment in generated config string (`// Extreme LOD / Potato Profile (100% sv_pure 1 safe - 0% .vpk modification)`).
  - `src\gui\Menu.cpp:242`: UI tooltip string (`"Форсирует ультра-низкие мип-мапы текстур (Potato textures) без модификации .vpk (100%% sv_pure 1 safe)"`).
- Zero functions open, parse, write, modify, or replace `.vpk` files under game directories.
- All LOD / Potato optimizations operate exclusively via Valve `cs2_video.txt` engine configuration and driver registry profiles.
- SHA-256 byte immutability verified across simulated game packages (`pak01_dir.vpk`, `pak01_000.vpk`, `pak01_001.vpk`).

### 1.4 Compilation & Test Execution Results
- **Clean MSBuild Rebuild**:
  - Command: `& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" cs2-optimizer.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 -m`
  - Output: `cs2-optimizer.vcxproj -> C:\Users\User\Desktop\Projects\cs2-optimizer\bin\Release\cs2-optimizer.exe`, 0 errors, 0 warnings. Exit code 0.
- **Anti-Cheat Forensic Verification**:
  - Command: `python tests/e2e/test_challenger2_ac_svpure.py`
  - Result: `ALL EMPIRICAL CHALLENGER 2 VERIFICATION CHECKS PASSED!` Exit code 0.
- **Full E2E Test Suite**:
  - Command: `python tests/e2e/run_tests.py`
  - Result: `188 Total Tests Run in 2.584s | Passed: 188 | Failed: 0 | Errors: 0 | Skipped: 0` (183 python tests + 5 Direct3D 11 / DXGI native C++ harness tests). Exit code 0.
- **Deep Topology & Kernel Isolation Test**:
  - Command: `python tests/e2e/test_challenger2_empirical_deep.py`
  - Result: `ALL CHALLENGER 2 EMPIRICAL DEEP VERIFICATIONS PASSED SUCCESSFULLY`. Exit code 0.

---

## 2. Logic Chain

1. **Anti-Cheat Safety**:
   - `ORIGINAL_REQUEST.md` (§2026-10-05T18:58:10Z) mandates: "категорический запрет на любые внутриигровые инъекции, хуки или модификацию памяти cs2.exe. Все твики — исключительно на уровне ОС, реестра, планировщика CPU и конфигурационных файлов. Никаких правок .vpk файлов (защита от sv_pure 1)."
   - Both PE import analysis and disassembly of the `.text` machine code confirm 0 forbidden injection/memory APIs and 0 forbidden access rights. The handles acquired by the optimizer are strictly confined to `0x0200` and `0x1100`, which the Windows kernel enforces as memory-isolated.
2. **Game Asset Integrity**:
   - Inspection of all source code reveals zero `.vpk` file manipulation routines. File hashes before and after optimizer routines confirm byte-exact preservation. This satisfies `sv_pure 1` compliance.
3. **Genuine Logic Implementation**:
   - The modules `SystemTimer`, `CpuAffinity`, `MemoryCleaner`, and `Optimizer` use genuine Win32 and NT kernel APIs (`NtSetTimerResolution`, `GetLogicalProcessorInformationEx`, `NtSetSystemInformation`, `EmptyWorkingSet`). No hardcoded return values, facade stubs, or mock shortcuts were found.
4. **Independent Build and Test Validation**:
   - Rebuilding the project from clean source confirmed 0 compiler or linker errors.
   - All 188 unit, integration, and forensic tests passed without regressions or bypasses.

---

## 3. Caveats

- Operating system level privileges: `NtSetSystemInformation` (`MemoryPurgeStandbyList`) and registry keys under `HKLM` require administrative execution; when run without elevation, the components handle `ERROR_ACCESS_DENIED` gracefully without throwing exceptions or crashing.
- Intel Hybrid and AMD dual-CCD X3D topology detection relies on `GetLogicalProcessorInformationEx` reporting from the Windows scheduler; for non-hybrid host environments, verified heuristic model fallbacks provide correct masking.
- No caveats on integrity, safety, or compliance.

---

## 4. Conclusion

**Verdict: CLEAN**

Milestone 1 work product and binary `bin\Release\cs2-optimizer.exe` adhere 100% to all anti-cheat, architectural, and integrity constraints:
- Zero memory tampering or injection APIs.
- All `OpenProcess` call sites use strictly safe rights (`0x0200` and `0x1100`).
- Zero `.vpk` tampering (`sv_pure 1` safe).
- Genuine, robust Win32/NT implementations across `SystemTimer`, `CpuAffinity`, `MemoryCleaner`, and `Optimizer`.
- 188 / 188 tests passing cleanly.
- MSBuild Release x64 compilation succeeded with 0 warnings and 0 errors.

---

## 5. Verification Method

To independently reproduce the forensic integrity verification:

1. **Verify Clean MSBuild Compilation**:
   ```powershell
   & "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" cs2-optimizer.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 -m
   ```
   *Expected*: Exit code 0, 0 warnings, 0 errors. Output: `bin\Release\cs2-optimizer.exe`.

2. **Execute Anti-Cheat and PE Disassembly Audit**:
   ```powershell
   python tests/e2e/test_challenger2_ac_svpure.py
   ```
   *Expected*: `[PASS] 1. PE Import Table is 100% clean`, `[PASS] 2. All binary OpenProcess call sites use strictly safe rights (0% VM_READ/VM_WRITE)`, `[PASS] 3. Source code OpenProcess call sites contain zero memory access flags`, `[PASS] 4. Zero .vpk file modifications`.

3. **Execute Deep Kernel Isolation & Affinity Matrix Verification**:
   ```powershell
   python tests/e2e/test_challenger2_empirical_deep.py
   ```
   *Expected*: All 15 CPU topology test cases pass; kernel security proof confirms `0x0200` and `0x1100` handles return `ERROR_ACCESS_DENIED` on memory operations.

4. **Execute Full E2E Test Suite**:
   ```powershell
   python tests/e2e/run_tests.py
   ```
   *Expected*: 188 Total Tests Run, 188 Passed, 0 Failed, 0 Errors.
