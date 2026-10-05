# Dispatch: Explorer Survey 3 (Frame Generation, DX11 Overlay, AC Safety & HUD)

## Objective
Investigate and design the technical specifications and architecture for Requirements R2 and R3:
1. Universal Frame Generation (x2/x3) via DX11 overlay:
   - Capture mechanisms: `IDXGIOutputDuplication` / Windows Graphics Capture API (DirectX 11).
   - Real-time frame interpolation / blending algorithm (e.g. motion estimation / optical flow / frame interpolation shader / temporal blending) with buffering latency <= 1 frame.
   - Low CPU overhead (<7% on Intel Core i5-1240P / Iris Xe).
   - Cursor handling without visual artifacts.
2. Anti-cheat & Security isolation:
   - 0% memory read/write of `cs2.exe` (no `OpenProcess` with `PROCESS_VM_READ`, `PROCESS_VM_WRITE`, `PROCESS_ALL_ACCESS`, etc.).
   - Transparent overlay window (`WS_EX_LAYERED`, `WS_EX_TRANSPARENT`, `WS_EX_TOPMOST`).
3. Menu & HUD:
   - Overlay menu toggles on `[RIGHT SHIFT]` / `[INSERT]`.
   - Compact HUD FPS and frametime (ms) counter.

## Scope Boundaries
- Read-only investigation and technical design.
- DO NOT modify any code.
- Report all findings in `handoff.md` in your working directory `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3`.

## Input Information
- Authoritative User Request: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- Project Directory: `C:\Users\User\Desktop\Projects\cs2-optimizer`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3` containing:
1. Concrete DX11 capture and frame generation pipeline architecture.
2. Low CPU overhead techniques and shader implementations.
3. AC-safe overlay window setup and hotkey input handling.
4. Accurate FPS and frametime measurement mechanics.
5. Integration plan into the overall project.

## Completion Criteria
Comprehensive report written to `handoff.md` and message sent back to orchestrator.


## 2026-10-05T10:29:51Z
You are FrameGen & Overlay Explorer for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3
You MUST read:
1. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md
2. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\DISPATCH.md

Investigate and design technical specifications for Requirements R2 and R3:
- Universal Frame Generation (x2/x3) via DX11 overlay using IDXGIOutputDuplication / Windows Graphics Capture API. Real-time frame interpolation shader, buffering latency <= 1 frame, mouse cursor handling without artifacts.
- Low CPU overhead (<7%) on Intel Core i5-1240P / Iris Xe.
- Anti-cheat safety: 0% memory read/write of cs2.exe (no OpenProcess with VM read/write rights, 100% Faceit AC Safe).
- Menu integration ([RIGHT SHIFT] / [INSERT]) and compact HUD FPS/Frametime counter.
Write your complete findings and technical design into:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\handoff.md
When done, send a message back to the orchestrator reporting completion and summarizing key findings.
