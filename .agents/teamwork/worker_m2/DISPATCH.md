## 2026-10-05T20:25:45Z
You are Worker M2 (System Tweaks, Network & GUI Worker) for the CS2 System Optimizer autonomous night sprint.

Your working directory is:
C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2\

Project root is:
C:\Users\User\Desktop\Projects\cs2-optimizer\

Mandatory inputs to read before starting:
1. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md (specifically section '## 2026-10-05T18:58:10Z')
2. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\orchestrator_2\PROJECT.md
3. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_1\analysis.md
4. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_3\analysis.md
5. C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1\handoff.md

MANDATORY INTEGRITY WARNING:
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

Your exclusive write ownership:
- `src/core/NetworkOptimizer.hpp` and `src/core/NetworkOptimizer.cpp`
- `src/core/ConfigGenerator.hpp` and `src/core/ConfigGenerator.cpp`
- `src/core/WindowsTweaks.hpp` and `src/core/WindowsTweaks.cpp`
- `src/core/Optimizer.hpp` and `src/core/Optimizer.cpp` (facade methods & profile logic)
- `src/gui/Menu.hpp` and `src/gui/Menu.cpp` (profile buttons & 1-click restore)
- `cs2-optimizer.vcxproj`

Requirements to implement for Milestone 2:
1. **NetworkOptimizer (R5)**:
   - Disable Nagle Algorithm: enumerate network interfaces under `HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces\{GUID}`, set `TcpAckFrequency = 1` and `TCPNoDelay = 1`.
   - Remove MMCSS Network Throttling: in `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile`, set `NetworkThrottlingIndex = 0xFFFFFFFF` and `SystemResponsiveness = 0`.
   - Provide `RestoreNetworkDefaults(std::string& status)`.
2. **ConfigGenerator (R5)**:
   - Sub-tick CFG parameters: writes `cl_net_buffer_ticks 0` and `rate 1000000` to `cs2_fps_boost.cfg` and `autoexec.cfg`.
   - Steam Audio optimizations: writes `snd_steamaudio_enable_perspective_correction 0`, `snd_spatialize_lerp 0`, `snd_headphone_eq 0`, `voice_always_sample_mic false`. Does NOT inflate `snd_mixahead`.
   - Provide `RestoreConfigDefaults(std::string& status)`.
3. **WindowsTweaks (R6)**:
   - GameBarPresenceWriter disabled: `AppCaptureEnabled = 0` and `ActivationType = 0` via registry.
   - Scheduler quantum: set `Win32PrioritySeparation = 0x26` (38 dec).
   - Core Unparking: `powercfg` command to set `CPMINCORES 100%`.
   - Disable Fullscreen Optimizations: `~ DISABLEDXMAXIMIZEDWINDOWEDMODE` in `AppCompatFlags\Layers`.
   - 1-Click Restore: resets `Win32PrioritySeparation` to default (0x2 or 0x18), resets GameBar, reverts core parking, clears AppCompatFlags.
4. **GUI Profiles in Menu (R6)**:
   - In `Menu.cpp` (e.g. in `QUICK_BOOST` tab):
     - Profile 1: «Турнир / Киберспорт (Zero Latency)» button: Native/1280x960, clean textures (LOD off), Frame Gen OFF, Sub-tick + Steam Audio CFG, High Priority + P-cores/CCD0 affinity, 0.5 ms dynamic focus.
     - Profile 2: «Экстремальный FPS (Potato Boost)» button: 1080x950, Extreme LOD ON, FSR Performance, Frame Gen ON (x2), Sub-tick + Audio + High Priority.
     - «1-Click Restore / Сброс в дефолт»: Reverts all registry keys, video settings, CFG files, and power settings.
5. **Optimizer Facade Integration**:
   - Coordinate all subsystems via `Optimizer` facade.
6. **Project Build & Test Verification**:
   - Update `cs2-optimizer.vcxproj` with the 3 new `.cpp` and 3 `.hpp` files.
   - Build via MSBuild Release x64: 0 errors and 0 warnings.
   - Run `python tests/e2e/run_tests.py`: all 188 tests pass.
   - Run `python tests/e2e/test_challenger2_ac_svpure.py`: 100% clean.
7. **Delivery**:
   - Write comprehensive handoff to `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m2\handoff.md`.
   - Send completion message to parent orchestrator.
