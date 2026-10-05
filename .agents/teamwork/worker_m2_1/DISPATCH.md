# Dispatch: Worker M2 (Universal Frame Generation x2/x3 DX11 Engine)

## Objective
Implement Requirement R2 and Milestone M2 in `C:\Users\User\Desktop\Projects\cs2-optimizer`:
1. **Module `FrameGenerator`**:
   - Create `src/framegen/FrameGenerator.hpp` and `src/framegen/FrameGenerator.cpp` conforming to the interface contract in `PROJECT.md § Interface Contracts`:
     - `namespace framegen { enum class Multiplier { X2 = 2, X3 = 3 }; class FrameGenerator; }`
     - Global alias `using FrameGenerator = framegen::FrameGenerator;`.
     - `Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext, HWND targetHwnd)`.
     - `Shutdown()`.
     - `SetEnabled(bool enabled)` and `IsEnabled()`.
     - `SetMultiplier(Multiplier mul)` and `GetMultiplier()`.
     - `ProcessAndRender(ID3D11RenderTargetView* pRTV, int screenWidth, int screenHeight)`.
     - Telemetry: `GetBaseFPS()`, `GetGeneratedFPS()`, `GetFrametimeMs()`, `GetCpuUsagePercent()`.
2. **DXGI Desktop Duplication Capture Engine**:
   - Query `IDXGIDevice`, find output, acquire `IDXGIOutputDuplication`.
   - Dedicated capture worker thread with zero CPU `memcpy` (textures stay 100% in GPU VRAM).
   - Prevent recursive capture mirror loops: use `SetWindowDisplayAffinity(targetHwnd, 0x00000011)` (`WDA_EXCLUDEFROMCAPTURE`).
3. **Double-Buffer Texture Ring & <= 1 Frame Latency**:
   - Circular buffer ($F_{t-1}, F_t$) holding the last 2 captured desktop frames in `ID3D11Texture2D`.
   - Buffering latency strictly <= 1 frame.
4. **Adaptive HLSL Temporal Interpolation Shader**:
   - Create `src/framegen/FrameGenShader.h` containing embedded HLSL shader code (or bytecode) for optical flow / gradient-based motion estimation and bidirectional warping ($F_{interp} = \text{AdaptiveBlend}(F_{t-1}, F_t)$).
   - Multiplier support for x2 ($t=0.5$) and x3 ($t=0.333, t=0.667$).
   - Photometric consistency check and disocclusion anti-ghosting.
5. **Mouse Cursor Handling Without Visual Artifacts**:
   - Native hardware cursor passthrough: hardware cursor is rendered by DWM/Windows on top of the topmost window, excluded from interpolation to guarantee zero cursor trailing, ghosting, or distortion.
6. **Low CPU Overhead (< 7%) & Faceit AC Safety**:
   - Zero CPU texture mapping; GPU-only shader processing.
   - Multimedia timer `timeBeginPeriod(1)` and lock-free atomic telemetry.
   - Zero memory read/write of `cs2.exe` (no `OpenProcess` with VM access rights, 100% Faceit AC Safe).
7. **Project File Update**:
   - Update `cs2-optimizer.vcxproj` to include `src\framegen\FrameGenerator.cpp`, `src\framegen\FrameGenerator.hpp`, `src\framegen\FrameGenShader.h`, and link `d3dcompiler.lib` if runtime shader compilation is used.
8. **Write Ownership**:
   - Exclusively owns: `src/framegen/FrameGenerator.hpp`, `src/framegen/FrameGenerator.cpp`, `src/framegen/FrameGenShader.h`, and `cs2-optimizer.vcxproj`.
   - Do NOT modify `src/core/Optimizer.*` or `src/gui/Menu.*`.

## MANDATORY INTEGRITY WARNING
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

## Input Information
- Authoritative User Request: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- Project Blueprint: `C:\Users\User\Desktop\Projects\cs2-optimizer\PROJECT.md`
- Survey Technical Report: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\handoff.md`

## Build Verification
Verify MSBuild in Release x64 succeeds with 0 errors:
`msbuild cs2-optimizer.vcxproj /p:Configuration=Release /p:Platform=x64 /nologo /v:m`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2_1` detailing all implementations, build results, and verification steps.


## 2026-10-05T10:57:39Z
You are Worker M2 for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2_1
You MUST read:
1. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md
2. C:\Users\User\Desktop\Projects\cs2-optimizer\PROJECT.md
3. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\handoff.md
4. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2_1\DISPATCH.md

DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Implement Requirement R2 and Milestone M2:
- Exclusive file ownership: src/framegen/FrameGenerator.hpp, src/framegen/FrameGenerator.cpp, src/framegen/FrameGenShader.h, cs2-optimizer.vcxproj.
- Implement FrameGenerator module with DXGI Desktop Duplication capture, double-buffer texture ring, adaptive HLSL temporal interpolation shader, cursor exclusion, <= 1 frame latency, < 7% CPU load, 0% memory read/write of cs2.exe.
- Update cs2-optimizer.vcxproj to include the new files and link d3dcompiler.lib.
- Verify build with MSBuild (Release x64).
Write your handoff report to:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2_1\handoff.md
Send a message back to the orchestrator when complete.
