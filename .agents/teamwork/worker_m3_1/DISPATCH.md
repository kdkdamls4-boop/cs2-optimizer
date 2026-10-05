# Dispatch: Worker M3 (Menu UI Integration & Real-time HUD FPS/Frametime Counter)

## Objective
Implement Requirement R3 and Milestone M3 in `C:\Users\User\Desktop\Projects\cs2-optimizer`:
1. **Menu Controls Integration (`src/gui/Menu.hpp` and `src/gui/Menu.cpp`)**:
   - Add dedicated, prominent controls with Russian labels:
     1. "Экстремальный LOD (Пластилиновые текстуры)" - Checkbox/Toggle calling `core::Optimizer::Get().SetExtremeLOD(state, status)`. Shows current state from `IsExtremeLODActive()`.
     2. "Генерация кадров (Frame Gen x2)" - Checkbox/Toggle calling `framegen::FrameGenerator::Get().SetEnabled(state)`. Include Multiplier selection (x2 / x3).
     3. "Применить разрешение 1080x950" - Action Button calling `core::Optimizer::Get().ApplyResolution1080x950(status)`. Displays feedback toast/status message.
     4. "Вернуть на дефолт" - Action Button calling `core::Optimizer::Get().RestoreDefaultConfig(status)`.
2. **Compact Real-Time HUD Counter (`src/gui/Menu.hpp` and `src/gui/Menu.cpp`)**:
   - Implement `static void RenderHUD()` in `Menu`:
     - Rendered persistently using `ImGui::GetBackgroundDrawList()` so it is visible even when the configuration menu is closed.
     - Positioned in top-left (e.g. `(15, 15)` screen coordinates).
     - Displays:
       - Base FPS (from `FrameGenerator::Get().GetBaseFPS()` or `ImGui::GetIO().Framerate`)
       - Generated visual FPS (from `FrameGenerator::Get().GetGeneratedFPS()`)
       - Frametime in milliseconds (from `FrameGenerator::Get().GetFrametimeMs()`)
       - Status badge: `[FG x2 ACTIVE]` or `[FG OFF]`
       - Dark translucent rounded background with crisp readable text.
     - Include an optional menu toggle to show/hide the HUD if desired, but enabled by default.
3. **Window & Overlay Integration (`src/gui/Window.hpp` and `src/gui/Window.cpp`)**:
   - In `Window::SpawnWindow` / Direct3D initialization:
     - Initialize `framegen::FrameGenerator::Get().Initialize(device, device_context, hwnd)`.
   - In `Window::StartRender()` / `Window::EndRender()` / loop:
     - When `FrameGenerator::Get().IsEnabled()` is true, call `FrameGenerator::Get().ProcessAndRender(render_target_view, screen_width, screen_height)` before rendering ImGui draw data.
     - Call `Menu::RenderHUD()`.
   - In `Window::DestroyWindow()` / Direct3D cleanup:
     - Call `framegen::FrameGenerator::Get().Shutdown()`.
4. **Hotkeys & High-Refresh Loop (`src/main.cpp`)**:
   - Ensure `VK_INSERT` and `VK_RSHIFT` toggle `Window::isOpen` (bypassing `VK_LSHIFT`).
   - In main rendering loop: when `FrameGenerator::Get().IsEnabled()` is true, DO NOT sleep 15ms when menu is closed (`std::this_thread::sleep_for(15ms)`). Run the loop unthrottled with `swap_chain->Present(0, 0)` so the overlay can present generated frames at high refresh rate (120-140+ FPS)!
5. **Write Ownership**:
   - Exclusively owns: `src/gui/Menu.hpp`, `src/gui/Menu.cpp`, `src/gui/Window.hpp`, `src/gui/Window.cpp`, and `src/main.cpp`.
   - Do NOT modify `src/core/Optimizer.*` or `src/framegen/*`.

## MANDATORY INTEGRITY WARNING
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

## Input Information
- Authoritative User Request: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- Project Blueprint: `C:\Users\User\Desktop\Projects\cs2-optimizer\PROJECT.md`
- Core Optimizer Headers: `C:\Users\User\Desktop\Projects\cs2-optimizer\src\core\Optimizer.hpp`
- FrameGen Headers: `C:\Users\User\Desktop\Projects\cs2-optimizer\src\framegen\FrameGenerator.hpp`

## Build & Test Verification
1. Run MSBuild in Release x64 to verify 0 errors:
   `msbuild cs2-optimizer.vcxproj /p:Configuration=Release /p:Platform=x64 /nologo /v:m`
2. Run test suite:
   `python tests\e2e\run_tests.py`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m3_1` detailing all changes made, compilation results, and verification steps.


## 2026-10-05T11:10:00Z
You are Worker M3 for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m3_1
Implement Requirement R3 and Milestone M3:
- Exclusive file ownership: src/gui/Menu.hpp, src/gui/Menu.cpp, src/gui/Window.hpp, src/gui/Window.cpp, src/main.cpp.
- Add the 4 required controls to Menu: "Экстремальный LOD (Пластилиновые текстуры)", "Генерация кадров (Frame Gen x2)", "Применить разрешение 1080x950", "Вернуть на дефолт".
- Add persistent compact HUD counter (Base FPS, Generated FPS, Frametime ms, status badge) rendered via ImGui::GetBackgroundDrawList().
- Integrate FrameGenerator initialization, shutdown, and render calls in Window.
- Ensure hotkeys [RIGHT SHIFT] / [INSERT] work smoothly and main loop does not throttle when FrameGen is active.
- Verify build with MSBuild (Release x64) and run tests (python tests\e2e\run_tests.py).
Write your handoff report to:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m3_1\handoff.md
Send a message back to the orchestrator when complete.
