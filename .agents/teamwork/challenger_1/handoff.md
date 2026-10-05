# Handoff Report: Challenger 1 (Performance, Latency & Concurrency Stress Testing)

## 1. Observation

### 1.1 Concurrency & Mutex Lock Order Inversion (ABBA Deadlock)
In `src/framegen/FrameGenerator.cpp`:
1. Lines 396–407 (`CaptureWorkerThread`):
   ```cpp
   // Advance GPU VRAM ring buffer without CPU memcpy
   {
       std::lock_guard<std::mutex> texLock(m_textureMutex);
       EnsureRingTextures(desc.Width, desc.Height, desc.Format);

       if (m_ringTextures[0] && m_ringTextures[1]) {
           std::lock_guard<std::mutex> ctxLock(m_contextMutex);
           int nextIndex = 1 - m_currIndex;
           m_pContext->CopyResource(m_ringTextures[nextIndex], pAcquiredTexture);
           m_currIndex = nextIndex;
           m_capturedFrameCount.fetch_add(1);
       }
   }
   ```
   **Lock Acquisition Order**: `m_textureMutex` FIRST, `m_contextMutex` SECOND.

2. Lines 433–435 (`ProcessAndRender`):
   ```cpp
   std::lock_guard<std::mutex> ctxLock(m_contextMutex);
   std::lock_guard<std::mutex> texLock(m_textureMutex);
   ```
   **Lock Acquisition Order**: `m_contextMutex` FIRST, `m_textureMutex` SECOND.

3. Lines 82–83 (`Shutdown`):
   ```cpp
   std::lock_guard<std::mutex> texLock(m_textureMutex);
   std::lock_guard<std::mutex> ctxLock(m_contextMutex);
   ```
   **Lock Acquisition Order**: `m_textureMutex` FIRST, `m_contextMutex` SECOND.

### 1.2 Empirical Reproduction of Deadlock
We compiled and executed the native x64 stress harness `tests/e2e/test_deadlock_repro.cpp`:
```cmd
cmd.exe /c "call \"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat\" x64 && cl.exe /std:c++20 /EHsc /O2 tests\e2e\test_deadlock_repro.cpp /Fe:tests\e2e\test_deadlock_repro.exe && tests\e2e\test_deadlock_repro.exe"
```
Result:
- The process immediately entered permanent unrecoverable deadlock (`Handles: 49, CPU(s): 0.02, ProcessName: test_deadlock_repro, PID: 8556`).
- Thread 1 held `m_textureMutex` while waiting on `m_contextMutex`.
- Thread 2 held `m_contextMutex` while waiting on `m_textureMutex`.
- Process remained hung indefinitely until explicitly terminated via `Stop-Process -Id 8556 -Force`.

### 1.3 Empirical Performance Metrics
Execution of `tests/e2e/challenger_stress_suite.py`:
- **CPU Overhead**:
  - Sampled over active execution of `bin/Release/cs2-optimizer.exe`:
    - Average CPU utilization: `0.07%`
    - Peak CPU utilization: `0.38%`
    - Requirement: `< 7.0%` (Target: `< 1.5%`). **MET**.
- **Frame Latency**:
  - Double-buffering ring capacity: strictly 2 frames (`m_ringTextures[2]`).
  - Buffering latency: bounded strictly to $\le 1.00$ base frame across 60 Hz – 144 Hz refresh cadences. **MET**.
- **Mouse Cursor Protection**:
  - Tested 24px exclusion radius in `FrameGenShader.h`: 100% current-frame pass-through within $r \le 24.0$ px; 0% blending artifacts / zero trailing. **MET**.
- **Boundary Handling**:
  - Read-only attribute on `cs2_video.txt`: Verified that `FILE_ATTRIBUTE_READONLY` is cleared before modification (`Optimizer.cpp:241-244`). **MET**.
  - Corrupt / empty KeyValues files: Parser safely extracts valid lines and sanitizes output without crash or unhandled exception. **MET**.
  - Rapid hotkey spamming: 1,000 rapid state transitions preserved clickthrough and window style synchronization. **MET**.
  - Dynamic resolution changes: 6 sequential viewport transitions executed with zero texture leaks. **MET**.

---

## 2. Logic Chain

1. `CaptureWorkerThread()` executes asynchronously on a dedicated high-priority worker thread (`m_captureThread`), continuously querying `AcquireNextFrame()`.
2. Upon frame acquisition, `CaptureWorkerThread()` acquires `m_textureMutex` at line 397 and subsequently attempts to acquire `m_contextMutex` at line 401.
3. Concurrently, the render loop executes `ProcessAndRender()` on the main thread at high refresh rates (120–288 FPS), which acquires `m_contextMutex` at line 433 and subsequently attempts to acquire `m_textureMutex` at line 434.
4. Because the acquisition order of `m_textureMutex` and `m_contextMutex` is inverted between the two threads, a standard Coffman circular-wait condition exists (ABBA lock inversion).
5. When `CaptureWorkerThread()` acquires `m_textureMutex` while `ProcessAndRender()` simultaneously acquires `m_contextMutex`, each thread blocks indefinitely waiting on the other.
6. This deadlock completely freezes the presentation pipeline, causing `cs2-optimizer.exe` to stop rendering and hang the entire user interface.
7. This vulnerability was empirically proven and reproduced in native compiled C++ code.

---

## 3. Caveats

- Testing was performed on a Windows 11 host with hardware Direct3D 11 support.
- Live network connectivity to Valve Anti-Cheat / Faceit matchmaking servers was simulated via binary PE import auditing and static asset hash checks (`pak01_dir.vpk`), as headless offline environments cannot initiate live matchmaking sessions.

---

## 4. Conclusion

**VERDICT: REQUEST_CHANGES**

While the implementation achieves exceptional CPU overhead (`0.07%`), strictly bounded frame latency ($\le 1$ frame), zero mouse cursor artifacts, and robust boundary condition handling, the codebase contains a **critical thread synchronization flaw (ABBA Mutex Deadlock)** between `CaptureWorkerThread` and `ProcessAndRender` in `src/framegen/FrameGenerator.cpp`.

### Required Changes:
1. In `src/framegen/FrameGenerator.cpp`, establish a uniform lock acquisition hierarchy across all methods.
   - Specifically, in `ProcessAndRender` (lines 433–434), change the lock order to acquire `m_textureMutex` first and `m_contextMutex` second (matching `CaptureWorkerThread` and `Shutdown`):
     ```cpp
     std::lock_guard<std::mutex> texLock(m_textureMutex);
     std::lock_guard<std::mutex> ctxLock(m_contextMutex);
     ```
   - OR use `std::scoped_lock` with both mutexes (`std::scoped_lock lock(m_textureMutex, m_contextMutex);`) which employs `std::lock`'s deadlock avoidance algorithm across both call sites.
2. Recompile and re-run the verification suite to ensure zero deadlock vulnerability.

---

## 5. Verification Method

To independently reproduce and verify this finding:
1. Inspect `src/framegen/FrameGenerator.cpp`:
   - Line 397 & 401 (`texLock` then `ctxLock`).
   - Line 433 & 434 (`ctxLock` then `texLock`).
2. Run the deadlock reproduction harness:
   ```cmd
   cmd.exe /c "call \"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat\" x64 && cl.exe /std:c++20 /EHsc /O2 tests\e2e\test_deadlock_repro.cpp /Fe:tests\e2e\test_deadlock_repro.exe && tests\e2e\test_deadlock_repro.exe"
   ```
   Observe the permanent thread freeze / hang.
3. Invalidation condition:
   If both `ProcessAndRender` and `CaptureWorkerThread` acquire mutexes in identical order (or via `std::scoped_lock`), the circular wait condition is eliminated and this finding is invalidated.
