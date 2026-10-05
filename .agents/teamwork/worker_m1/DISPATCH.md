## 2026-10-05T20:00:32Z
You are Worker M1 (Core Systems Worker) for the CS2 System Optimizer autonomous night sprint.

Your working directory is:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1\

Project root is:
C:\Users\User\Desktop\Projects\cs2-optimizer\

Mandatory inputs to read before starting:
1. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md (specifically section '## 2026-10-05T18:58:10Z')
2. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\orchestrator_2\PROJECT.md
3. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_1\analysis.md
4. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\analysis.md

MANDATORY INTEGRITY WARNING:
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Your exclusive write ownership:
- `src/core/SystemTimer.hpp` and `src/core/SystemTimer.cpp`
- `src/core/CpuAffinity.hpp` and `src/core/CpuAffinity.cpp`
- `src/core/MemoryCleaner.hpp` and `src/core/MemoryCleaner.cpp`
- `src/core/Optimizer.hpp` and `src/core/Optimizer.cpp` (facade integration)
- `cs2-optimizer.vcxproj` (adding new source and header files)

Requirements to implement for Milestone 1:
1. **SystemTimer (R2)**:
   - Dynamic loading of `NtSetTimerResolution` and `NtQueryTimerResolution` from `ntdll.dll` via `GetProcAddress`. Fallback to `timeBeginPeriod(1)`.
   - Set 0.5 ms resolution (5000 in 100ns units). Set `GlobalTimerResolutionRequests=1` in registry if elevated.
   - Dynamic focus tracking thread: periodically checks `GetForegroundWindow()`, queries process ID with `GetWindowThreadProcessId`. When `cs2.exe` is foreground window, activates 0.5 ms timer; when focus is lost (Alt-Tab, minimize, background), resets to OS default (e.g. 15.625 ms / unsets resolution). Clean reset on application shutdown.
2. **CpuAffinity (R3)**:
   - Sets `HIGH_PRIORITY_CLASS` safely using `OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid)`.
   - Intel Hybrid CPU topology mapping: uses `GetLogicalProcessorInformationEx(RelationProcessorCore, ...)`. Identifies P-cores (`EfficiencyClass == 1` or highest efficiency) vs E-cores (`EfficiencyClass == 0`). Computes affinity mask pinning `cs2.exe` to P-cores.
   - AMD Ryzen X3D dual-CCD topology: detects AMD dual-CCD X3D CPUs (e.g. Ryzen 9 7900X3D/7950X3D with asymmetrical L3 cache / 3D V-Cache). Pins `cs2.exe` to CCD0 (first 6 or 8 physical cores/threads). Gracefully defaults to full affinity on homogeneous CPUs (7800X3D single CCD, standard Intel/AMD).
   - Eliminates harmful `-threads` launch flag logic for AMD CPUs.
3. **MemoryCleaner (R4)**:
   - Standby List cache purge via dynamic call to `NtSetSystemInformation` with `SystemMemoryListInformation = 80` and `MemoryPurgeStandbyList = 4`. Acquires `SeProfileSingleProcessPrivilege` if elevated.
   - Working set trimming via `EmptyWorkingSet` / `SetProcessWorkingSetSize`, strictly excluding `cs2.exe` from working set trimming.
   - Auto-ISLC background monitoring thread: every 30s checks `GlobalMemoryStatusEx`. If available RAM is less than 1.5 GB (1536 MB), automatically triggers standby list and working set cache purge.
4. **Optimizer Facade Integration**:
   - Expose methods in `Optimizer.hpp` and `Optimizer.cpp` to initialize and control these subsystems.
5. **Project File Update & Verification**:
   - Add new files to `cs2-optimizer.vcxproj`.
   - Run MSBuild Release x64: must compile with 0 errors and 0 warnings.
   - Run existing test suite: `python tests/e2e/run_tests.py`: all 188 tests must pass.
6. **Delivery**:
   - Write comprehensive report to `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1\handoff.md`.
   - Send completion message to parent orchestrator.
