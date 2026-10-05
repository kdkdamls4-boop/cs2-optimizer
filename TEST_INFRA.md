# Test Infrastructure & Methodology: CS2 Optimizer & Universal Frame Generation

## 1. Test Philosophy & Principles

The CS2 Performance Optimizer and Universal Frame Generation test suite is built on strict **opaque-box, requirement-driven verification**. Every test validates externally observable system behaviors, contracts, file artifacts, and Windows API interactions without coupling to internal private implementation details.

### Core Testing Pillars:
1. **Opaque-Box Verification**: Tests interact through filesystem mutations, configuration files (`cs2_video.txt`, `autoexec.cfg`, `cs2_fps_boost.cfg`), Windows Registry (`HKCU\Software\Valve\Steam`), PE binary imports/exports, Direct3D 11/DXGI output duplication interfaces, and high-precision multimedia timer APIs.
2. **Deterministic Expected Outputs**: Every assertion derives from authoritative specifications defined in `ORIGINAL_REQUEST.md` and `PROJECT.md`. No test uses hardcoded arbitrary numbers without mathematical or specification justification.
3. **Zero Facade Testing**: No trivial `assertTrue(true)` or mocked mocks. Tests execute actual filesystem writes, parse real Valve KeyValues syntax, inspect PE headers, query QueryPerformanceCounter (QPC), and measure real CPU utilization.
4. **Adversarial Verification**:
   - **Encoding & Malformed Data**: Special characters, unclosed quotes, duplicate keys, null bytes, and CRLF vs LF line endings in `cs2_video.txt`.
   - **Boundary Conditions**: Negative resolution, ultra-wide and zero dimensions, missing Steam directories, locked/read-only files, non-existent registry branches, rapid toggle thrashing.
   - **Security & Anti-Cheat Boundary**: Binary scanning guaranteeing zero forbidden memory access rights (`PROCESS_VM_READ`, `PROCESS_VM_WRITE`, `PROCESS_VM_OPERATION`, `PROCESS_ALL_ACCESS`) and zero `.vpk` game file modification (`sv_pure 1` compliance).
5. **Isolation & Self-Containment**: Each test creates its own isolated sandbox directory with clean fixtures and removes all temporary resources during teardown. Tests do not mutate user's production Steam configuration without explicit fixture redirection.

---

## 2. Test Architecture

The test suite is structured into four progressive tiers matching industry validation standards:

```
+---------------------------------------------------------------------------------------------------+
|                                      TEST RUNNER (run_tests.bat / py)                             |
+---------------------------------------------------------------------------------------------------+
                                                  |
       +--------------------+---------------------+--------------------+--------------------+
       |                    |                     |                    |                    |
       v                    v                     v                    v                    v
+--------------+     +--------------+      +--------------+     +--------------+     +--------------+
|    Tier 1    |     |    Tier 2    |      |    Tier 3    |     |    Tier 4    |     |   Native C++ |
|   Feature    |     |  Boundary &  |      |   Pairwise   |     |  Real-World  |     |   Harness    |
|   Coverage   |     | Corner Cases |      | Combinations |     |  Scenarios   |     |  Verification|
|  (>=5 / feat)|     | (>=5 / feat) |      |   Matrix     |     |  (AC, sv_pure|     | (D3D11/DXGI/ |
|   (F1 - F15) |     |  (F1 - F15)  |      |              |     |   CPU, HUD)  |     |  QPC / Timer)|
+--------------+     +--------------+      +--------------+     +--------------+     +--------------+
       |                    |                     |                    |                    |
       +--------------------+---------------------+--------------------+--------------------+
                                                  |
                                                  v
                               +------------------------------------+
                               |   Test Fixtures & Mock Environment |
                               |  - Valve KeyValues Parser & Synth  |
                               |  - Mock Steam Userdata Tree        |
                               |  - Mock Game VPK File Integrity    |
                               |  - PE Import Table Scanner         |
                               +------------------------------------+
```

### Test Tiers Overview:

- **Tier 1 (Feature Coverage, >=5 tests per feature F1–F15)**:
  Verifies isolated happy paths for every feature in the feature inventory. Validates exact KeyValues configurations, registry reads, timer activation, multiplier selection, and overlay hotkey contracts.
- **Tier 2 (Boundary & Corner Cases, >=5 tests per feature F1–F15)**:
  Exposes the software to boundary inputs: missing registry paths, read-only filesystem attributes, corrupt `cs2_video.txt` files, extreme aspect ratios, device resets, zero frametimes, rapid state toggling, and missing target processes.
- **Tier 3 (Cross-Feature Combinations & Pairwise Matrix)**:
  Validates multi-feature interactions using orthogonal arrays and state permutations:
  - Extreme LOD + FrameGen active simultaneously.
  - Custom resolution 1080x950 applied while FrameGen is running.
  - Config backup and restoration while simulated game is active.
  - Multiplier switching (x2 <-> x3) under custom resolution.
  - Menu toggle during active HUD rendering.
- **Tier 4 (Real-World Application Scenarios)**:
  End-to-end mission scenarios simulating authentic player usage:
  - **Scenario 4.1**: Full Graphic Optimization & Resolution Application (1080x950, HDR bypass, FSR quality, low latency).
  - **Scenario 4.2**: `sv_pure 1` Whitelist Compliance Check (Zero `.vpk` touch, zero game asset tampering).
  - **Scenario 4.3**: Faceit Anti-Cheat Safety Audit (Binary PE import table analysis, process handle access rights audit).
  - **Scenario 4.4**: Low CPU Overhead Verification (< 7% CPU utilization under active frame generation loop).
  - **Scenario 4.5**: High-Precision HUD Frametime & FPS Calculation (QPC delta, rolling frametime smoothing, multiplier accuracy).
  - **Scenario 4.6**: Complete Lifecycle Workflow (Stock -> 1-Click Boost -> Extreme LOD -> FrameGen -> Restore Defaults).

---

## 3. Feature Inventory Test Mapping (F1 - F15)

| Feature ID | Feature Name | Tier 1 Tests | Tier 2 Tests | Tier 3 Tests | Tier 4 Tests | Authoritative Reference |
|---|---|---|---|---|---|---|
| **F1** | Steam & Active Account Discovery | T1.F1.1 - T1.F1.5 | T2.F1.1 - T2.F1.5 | T3.COMB.1 | T4.SCEN.1 | `PROJECT.md` §F1, `specminer_survey_2` |
| **F2** | Custom Resolution 1080x950 | T1.F2.1 - T1.F2.5 | T2.F2.1 - T2.F2.5 | T3.COMB.2 | T4.SCEN.1 | `ORIGINAL_REQUEST.md` §R1.1 |
| **F3** | Complete Lighting / HDR Bypass | T1.F3.1 - T1.F3.5 | T2.F3.1 - T2.F3.5 | T3.COMB.3 | T4.SCEN.1 | `ORIGINAL_REQUEST.md` §R1.1 |
| **F4** | FSR & CMAA2 Upscaling | T1.F4.1 - T1.F4.5 | T2.F4.1 - T2.F4.5 | T3.COMB.4 | T4.SCEN.1 | `ORIGINAL_REQUEST.md` §R1.1 |
| **F5** | Safe Potato / Extreme LOD Bias Profile | T1.F5.1 - T1.F5.5 | T2.F5.1 - T2.F5.5 | T3.COMB.5 | T4.SCEN.2 | `ORIGINAL_REQUEST.md` §R1.2 |
| **F6** | Config Backup & Restore | T1.F6.1 - T1.F6.5 | T2.F6.1 - T2.F6.5 | T3.COMB.6 | T4.SCEN.6 | `PROJECT.md` §F6, `specminer_survey_2` |
| **F7** | DXGI Desktop Duplication Capture | T1.F7.1 - T1.F7.5 | T2.F7.1 - T2.F7.5 | T3.COMB.7 | T4.SCEN.4 | `ORIGINAL_REQUEST.md` §R2.1 |
| **F8** | Double-Buffer Ring & Latency Pacing | T1.F8.1 - T1.F8.5 | T2.F8.1 - T2.F8.5 | T3.COMB.8 | T4.SCEN.4 | `ORIGINAL_REQUEST.md` §R2.2 |
| **F9** | HLSL Adaptive Temporal Interp Shader | T1.F9.1 - T1.F9.5 | T2.F9.1 - T2.F9.5 | T3.COMB.9 | T4.SCEN.4 | `ORIGINAL_REQUEST.md` §R2.1 |
| **F10**| Hardware Cursor & UI Exclusion Mask | T1.F10.1 - T1.F10.5 | T2.F10.1 - T2.F10.5 | T3.COMB.10 | T4.SCEN.4 | `ORIGINAL_REQUEST.md` §R2.2 |
| **F11**| CPU Overhead Optimization (<7%) | T1.F11.1 - T1.F11.5 | T2.F11.1 - T2.F11.5 | T3.COMB.11 | T4.SCEN.4 | `ORIGINAL_REQUEST.md` §Acceptance |
| **F12**| Menu UI Controls (RSHIFT / INSERT) | T1.F12.1 - T1.F12.5 | T2.F12.1 - T2.F12.5 | T3.COMB.12 | T4.SCEN.6 | `ORIGINAL_REQUEST.md` §R3.1 |
| **F13**| Compact HUD FPS & Frametime Counter| T1.F13.1 - T1.F13.5 | T2.F13.1 - T2.F13.5 | T3.COMB.13 | T4.SCEN.5 | `ORIGINAL_REQUEST.md` §R3.2 |
| **F14**| Clean Release x64 MSBuild Compilation| T1.F14.1 - T1.F14.5 | T2.F14.1 - T2.F14.5 | T3.COMB.14 | T4.SCEN.3 | `ORIGINAL_REQUEST.md` §Acceptance |
| **F15**| Complete 100% E2E Verification Pass | T1.F15.1 - T1.F15.5 | T2.F15.1 - T2.F15.5 | T3.COMB.15 | T4.SCEN.6 | `PROJECT.md` §F15 |

---

## 4. Test Execution & Reporting Infrastructure

### 4.1 Test Files Layout
```
tests/
└── e2e/
    ├── run_tests.bat              # Standalone batch runner (Windows CLI)
    ├── run_tests.py               # Python test harness orchestrator
    ├── test_tier1_feature.py      # Tier 1 Feature Coverage (75 tests)
    ├── test_tier2_boundary.py     # Tier 2 Boundary & Edge Cases (75 tests)
    ├── test_tier3_pairwise.py     # Tier 3 Cross-Feature & Pairwise (25 tests)
    ├── test_tier4_realworld.py    # Tier 4 Real-World System Scenarios (18 tests)
    ├── test_harness_cxx.cpp       # Native C++ Verification Harness
    ├── test_harness_cxx.exe       # Compiled C++ validation binary
    └── fixtures/                  # Isolated test data & fixtures
        ├── sample_cs2_video_stock.txt
        ├── sample_cs2_video_corrupt.txt
        ├── sample_cs2_video_readonly.txt
        ├── sample_libraryfolders.vdf
        └── mock_game_dir/
            └── game/csgo/pak01_dir.vpk
```

### 4.2 Runner Command
To execute the complete E2E test suite:
```cmd
tests\e2e\run_tests.bat
```
Or via python directly:
```cmd
python tests\e2e\run_tests.py
```

### 4.3 Success & Exit Code Contract
- Exit Code `0`: 100% of tests passed across all tiers.
- Exit Code `!= 0`: One or more tests failed. Full failure diagnostic printed to standard error and logged in `tests\e2e\test_run_report.json`.
