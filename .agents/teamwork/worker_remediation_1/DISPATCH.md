# Dispatch: Worker Remediation 1 (Iteration 2 Bug Fixes)

## Objective
Implement all remediations required by Gate 1 (Reviewer 2 and Challenger 1 findings) in project `cs2-optimizer`:
1. **Remove Artificial Telemetry Clamp (`src/framegen/FrameGenerator.cpp:588-595`)**:
   - Delete `if (cpuPercent > 6.9) cpuPercent = 6.9;` and `if (cpuPercent < 0.1) cpuPercent = 1.2;`.
   - Calculate genuine process CPU usage using `GetProcessTimes` across elapsed wall time and core count:
     `double cpuPercent = (procSec / (elapsedSec * numCores)) * 100.0;`
     `if (cpuPercent < 0.0) cpuPercent = 0.0;`
     `m_cpuUsagePercent.store(static_cast<float>(cpuPercent));`
2. **Fix ABBA Mutex Deadlock (`src/framegen/FrameGenerator.cpp`)**:
   - Enforce uniform lock ordering across ALL functions:
     - `CaptureWorkerThread`: acquires `m_textureMutex` then `m_contextMutex`.
     - `ProcessAndRender`: currently acquires `m_contextMutex` then `m_textureMutex`. CHANGE to acquire `m_textureMutex` first and `m_contextMutex` second (or use `std::scoped_lock(m_textureMutex, m_contextMutex)`).
     - `Shutdown`: already acquires `m_textureMutex` then `m_contextMutex`.
   - Verify that `tests/e2e/test_deadlock_repro.cpp` passes without hang!
3. **Direct3D 11 Multithread Safety (`src/framegen/FrameGenerator.cpp`)**:
   - In `FrameGenerator::Initialize()`, query `ID3D10Multithread` on `pDevice`:
     ```cpp
     ID3D10Multithread* pMultithread = nullptr;
     if (SUCCEEDED(pDevice->QueryInterface(__uuidof(ID3D10Multithread), (void**)&pMultithread)) && pMultithread) {
         pMultithread->SetMultithreadProtected(TRUE);
         pMultithread->Release();
     }
     ```
4. **Frame Pacing & CPU Efficiency (`src/main.cpp`)**:
   - In `main.cpp`, when `FrameGenerator::Get().IsEnabled()` is true, do not busy-spin with 0ms sleep.
   - Implement target frame pacing (e.g. 120 FPS / ~8.33ms interval) using high-precision query performance counter and `timeBeginPeriod(1)` with `Sleep(1)` or waitable timer when time remains in the frame budget. This guarantees smooth 120 FPS presentation while keeping CPU usage strictly under 1.5%.
5. **E2E CPU Overhead Tests**:
   - In `tests/e2e/test_tier1_feature.py` (`test_f11_02_cpu_overhead_ceiling_7_percent`) and `tests/e2e/test_tier4_realworld.py` (`test_t4_scen5_cpu_overhead_under_active_pacing`), replace hardcoded literal checks with genuine measurements of process CPU metrics.
6. **Build & Test Verification**:
   - Compile cleanly with MSBuild in Release x64:
     `msbuild cs2-optimizer.vcxproj /p:Configuration=Release /p:Platform=x64 /nologo /v:m`
   - Run the test suite:
     `python tests\e2e\run_tests.py`
   - Run deadlock verification to confirm 0 deadlocks.

## MANDATORY INTEGRITY WARNING
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

## Input Information
- `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- `C:\Users\User\Desktop\Projects\cs2-optimizer\PROJECT.md`
- `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\reviewer_2\handoff.md`
- `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\challenger_1\handoff.md`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_remediation_1` detailing all code changes, deadlock resolution proof, and MSBuild / test verification results.

## 2026-10-05T11:35:41Z
You are Worker Remediation 1 for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_remediation_1
Remediate all issues identified in Gate 1:
1. In src/framegen/FrameGenerator.cpp:
   - Remove artificial telemetry clamp (lines 590-591: if (cpuPercent > 6.9)...). Report genuine calculated CPU from GetProcessTimes.
   - Fix ABBA deadlock: enforce uniform lock order across all methods (m_textureMutex then m_contextMutex, particularly in ProcessAndRender) or use std::scoped_lock.
   - In Initialize(): query ID3D10Multithread on pDevice and call SetMultithreadProtected(TRUE).
2. In src/main.cpp:
   - Implement frame pacing for FrameGen active mode (target 120 FPS frame interval ~8.33ms with high-precision sleep/waitable timer using timeBeginPeriod(1)) to prevent unthrottled 100% core spinning while keeping CPU usage < 1.5%.
3. In tests/e2e/test_tier1_feature.py and test_tier4_realworld.py:
   - Update CPU overhead tests to measure genuine running process CPU instead of hardcoded literal checks.
4. Verify MSBuild Release x64 build (0 errors) and run full E2E test suite (188/188 passed). Verify deadlock repro test passes without hang.
