# Night Sprint Master Plan — orchestrator_2

## Objectives
Implement the complete CS2 system optimizer backlog from `TODO_QUEUE.md` and `ORIGINAL_REQUEST.md` (R1 - R6):
1. VAC Safety Audit & Zero-Injection Architecture (R1)
2. Windows 0.5 ms Timer Resolution & Dynamic Latency Management (R2)
3. CPU Core Affinity & Priority Manager (Intel Hybrid & AMD X3D) (R3)
4. RAM / Standby List Cleaner & Auto-ISLC (R4)
5. Sub-Tick Network Stack & Steam Audio Offload (R5)
6. DWM/Windows Tweaks & GUI Profiles (R6)

## Acceptance Criteria
- MSBuild Release x64 builds with 0 errors and 0 critical warnings (`bin\Release\cs2-optimizer.exe`).
- All 188 existing E2E tests + newly added tests pass.
- Mark each closed item [x] in TODO_QUEUE.md with corresponding git commits (`feat: ...`).
- Comprehensive `SPRINT_REPORT.md` and `.agent/pitfall_registry.md` upon completion.
- Binary veto by Forensic Auditor (`teamwork_preview_auditor`): must pass CLEAN.

## Roadmap & Milestones

### Phase 0: Survey & Codebase Grounding
- Dispatch 3 parallel Explorers:
  - **Explorer 1 (Codebase & Build Setup)**: Inspect existing C++ source structure (`src/core`, `src/gui`, `src/framegen`, `main.cpp`, `cs2-optimizer.vcxproj`), MSBuild command line, dependencies, header includes.
  - **Explorer 2 (Test Infrastructure & Runner)**: Inspect the 188 existing E2E tests (`tests/e2e`), `run_tests.bat`, test runners, how tests are executed and verified.
  - **Explorer 3 (Backlog Architecture & Security Baseline)**: Inspect TODO_QUEUE.md items R1-R6, verify VAC safety constraints (no OpenProcess PROCESS_ALL_ACCESS, no WriteProcessMemory, no hooks, no VPK edits), evaluate Win32 APIs and registry keys needed.

### Phase 1: Decomposition & Spec Finalization
- Synthesize survey findings into updated `PROJECT.md` and feature inventory.
- Verify dependency graph between modules.

### Phase 2: Implementation & Verification Loop (M1 to M6)
For each milestone:
1. Explorer: design implementation strategy & interfaces
2. Worker: implement C++ logic, tests, and git commit (`feat: ...`)
3. Reviewers (2): code quality, robustness, interface conformance, build & test check
4. Challengers (2): stress test, edge cases, regression check
5. Forensic Auditor: zero-injection VAC safety verification (hard veto)
6. Gate evaluation: ALL must pass before marking milestone done

### Phase 3: Final E2E Integration & Build Hardening
- Run full test suite (188 existing + all new tests).
- Build Release x64 and verify 0 errors / 0 warnings.
- Verify `TODO_QUEUE.md` all items `[x]`.

### Phase 4: Reporting & Completion
- Produce `SPRINT_REPORT.md` and `.agent/pitfall_registry.md`.
- Handoff & report to parent.
