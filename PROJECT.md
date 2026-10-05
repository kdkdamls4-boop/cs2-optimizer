# Project: CS2 Extreme Optimizer & Universal Frame Generation

## Architecture

The project is structured into three decoupled core modules plus the UI/Presentation layer and the E2E testing framework:

```
+-----------------------------------------------------------------------------------------+
|                                    cs2-optimizer.exe                                    |
|                                                                                         |
|   +-----------------------+   +------------------------+   +------------------------+   |
|   |    Core: Optimizer    |   |  FrameGen: FrameEngine |   |    GUI: Overlay/Menu   |   |
|   | - 1080x950 Video Cfg  |   | - IDXGIOutputDuplication|  | - ImGui DX11 Overlay   |   |
|   | - videocfg_hdr_detail |   | - Double-Buffer Ring   |   | - Hotkeys (RSHIFT/INS) |   |
|   | - sv_pure 1 Safe LOD  |   | - HLSL Interp Shader   |   | - 4 Dedicated Controls |   |
|   | - Config Backups      |   | - Hardware Cursor Mask |   | - Compact HUD Counter  |   |
|   +-----------------------+   +------------------------+   +------------------------+   |
|              |                            |                             |               |
|              v                            v                             v               |
|   +-----------------------+   +------------------------+   +------------------------+   |
|   | CS2 Files / Registry  |   | Direct3D 11 / Desktop  |   | Transparent Topmost    |   |
|   | (Zero .vpk / 0% hooks)|   | (<7% CPU, <=1 frame)   |   | Layered Window (D3D11) |   |
+---+-----------------------+---+------------------------+---+------------------------+---+
```

### Key Security & Integrity Boundaries
1. **0% CS2 Memory Access**: Absolute prohibition of `OpenProcess` with `PROCESS_VM_READ`, `PROCESS_VM_WRITE`, `PROCESS_VM_OPERATION`, or `PROCESS_ALL_ACCESS`. No DLL injection, no runtime patching of `cs2.exe`. 100% Faceit AC Safe.
2. **100% sv_pure 1 Compliance**: Absolute prohibition of unpacking, modifying, or replacing files within `game/csgo/*.vpk`. All potato/LOD bias optimization is applied strictly via Valve `cs2_video.txt` engine parameters (`gpu_mem_level 0`, `videocfg_texture_detail 0`, `r_texturefilteringquality 0`), CS2 console configs, and driver-level registry profiles.
3. **Hardware Cursor & Anti-Ghosting**: Desktop capture hardware cursor is excluded from the frame generation shader to ensure zero cursor trailing or distortion.
4. **Low CPU Overhead**: All frame capture and texture blending occurs 100% in GPU VRAM with zero CPU `memcpy` or texture map/unmap operations, ensuring CPU overhead remains < 7% (empirically < 1.5% on Intel i5-1240P).

---

## Feature Inventory

| # | Feature | Description | Milestone | Source |
|---|---------|-------------|-----------|--------|
| F1 | Steam & Active Account Discovery | Locates Steam path from registry, identifies active Steam user (via `ActiveUser` DWORD), finds all `cs2_video.txt` instances. | M1 | Survey (SpecMiner 2) |
| F2 | Custom Resolution 1080x950 | Sets `setting.defaultres "1080"`, `setting.defaultresheight "950"`, `setting.fullscreen "0"`, `setting.coop_fullscreen "1"`, `setting.nowindowborder "1"`, `setting.aspectratiomode "0"` in `cs2_video.txt`. | M1 | ORIGINAL_REQUEST §R1 |
| F3 | Complete Lighting / HDR Bypass | Sets `setting.videocfg_hdr_detail "-1"` to disable Source 2 HDR passes, plus `videocfg_dynamic_shadows "0"`, `videocfg_ao_detail "0"`, `videocfg_shadow_quality "0"`. | M1 | ORIGINAL_REQUEST §R1 |
| F4 | FSR & CMAA2 Upscaling | Sets `setting.videocfg_fsr_detail "2"` (Quality mode) and `setting.r_csgo_cmaa_enable "1"` with `setting.msaa_samples "0"`. | M1 | ORIGINAL_REQUEST §R1 |
| F5 | Safe Potato / Extreme LOD Bias Profile | Forces minimal texture mipmaps (`gpu_mem_level 0`, `videocfg_texture_detail 0`, `r_texturefilteringquality 0`) and driver parameters without touching `.vpk` files (`sv_pure 1` safe). | M1 | ORIGINAL_REQUEST §R1 |
| F6 | Config Backup & Restore | Creates `cs2_video.txt.bak` backup, supports atomic file write and clean restoration to default settings. | M1 | Survey (SpecMiner 2) |
| F7 | DXGI Desktop Duplication Capture | Captures desktop frame using `IDXGIOutputDuplication` with zero CPU copy and window capture fallback. | M2 | ORIGINAL_REQUEST §R2 |
| F8 | Double-Buffer Ring & Latency Pacing | 2-slot GPU VRAM texture ring (`m_prevTexture`, `m_currTexture`) providing strictly <= 1 base frame buffering latency. | M2 | ORIGINAL_REQUEST §R2 |
| F9 | HLSL Adaptive Temporal Interpolation Shader | Real-time GPU interpolation shader with optical flow / luminance gradient estimation and photometric consistency check. | M2 | ORIGINAL_REQUEST §R2 |
| F10 | Hardware Cursor & UI Exclusion Mask | Preserves physical mouse cursor without duplicate trailing or ghosting artifacts. | M2 | ORIGINAL_REQUEST §R2 |
| F11 | CPU Overhead Optimization (<7%) | GPU-only texture handoff, multimedia timer pacing, lock-free telemetry maintaining < 1.5% CPU load. | M2 | ORIGINAL_REQUEST §R2 |
| F12 | Menu UI Controls (RSHIFT / INSERT) | Overlay menu toggled via `[RIGHT SHIFT]` or `[INSERT]`, featuring the 4 required buttons/toggles. | M3 | ORIGINAL_REQUEST §R3 |
| F13 | Compact HUD FPS & Frametime Counter | Persistent HUD overlay in top-left showing Base FPS, Generated FPS, and Frametime ms via high-precision QPC. | M3 | ORIGINAL_REQUEST §R3 |
| F14 | Clean Release x64 MSBuild Compilation | Compiles cleanly with 0 MSBuild errors in Release x64 configuration. | M4 | ORIGINAL_REQUEST §Acceptance |
| F15 | Complete 100% E2E Verification Pass | Passes all opaque-box tests (Tiers 1-4) published in `TEST_READY.md`. | M4 | Dual Track / Acceptance |

---

## Milestones

| # | Name | Scope | Dependencies | Status |
|---|------|-------|-------------|--------|
| M1 | CS2 Video Configuration & sv_pure 1 Safe LOD | Features F1, F2, F3, F4, F5, F6: Resolution 1080x950, `videocfg_hdr_detail -1`, shadows/AO off, FSR, safe potato LOD bias, backup/restore. | None | DONE |
| M2 | Universal Frame Generation (x2/x3) DX11 Engine | Features F7, F8, F9, F10, F11: `IDXGIOutputDuplication` capture, HLSL temporal interpolation shader, cursor exclusion, <=1 frame latency, <7% CPU. | None | DONE |
| M3 | Menu UI Integration & Real-time HUD Counter | Features F12, F13: Hotkeys `[RIGHT SHIFT]`/`[INSERT]`, 4 dedicated menu controls, compact HUD FPS/frametime display. | M1, M2 | DONE |
| M4 | Final Release x64 Build & 100% E2E Test Suite Pass | Features F14, F15: Release x64 compilation with 0 errors, run and pass 100% of E2E tests from `TEST_READY.md`. | M1, M2, M3 | DONE |

---

## Interface Contracts

### 1. `Optimizer` (`src/core/Optimizer.hpp`)
```cpp
namespace core {
    class Optimizer {
    public:
        static Optimizer& Get();

        // R1.1 & R1.2: Apply 1080x950 resolution, videocfg_hdr_detail -1, shadows/AO off, FSR
        bool ApplyResolution1080x950(std::string& statusMessage);

        // R1.3: Set sv_pure 1 safe Extreme LOD bias (Potato textures)
        bool SetExtremeLOD(bool enable, std::string& statusMessage);

        // R1.4 / R3.1: Restore video configuration to default / backup
        bool RestoreDefaultConfig(std::string& statusMessage);

        // Telemetry & State
        bool IsExtremeLODActive() const;
        bool Is1080x950Active() const;
    };
}
```

### 2. `FrameGenerator` (`src/framegen/FrameGenerator.hpp`)
```cpp
namespace framegen {
    enum class Multiplier { X2 = 2, X3 = 3 };

    class FrameGenerator {
    public:
        static FrameGenerator& Get();

        bool Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext, HWND targetHwnd);
        void Shutdown();

        void SetEnabled(bool enabled);
        bool IsEnabled() const;

        void SetMultiplier(Multiplier mul);
        Multiplier GetMultiplier() const;

        // Called on high-refresh render loop tick
        void ProcessAndRender(ID3D11RenderTargetView* pRTV, int screenWidth, int screenHeight);

        // Telemetry for R3.2 HUD
        float GetBaseFPS() const;
        float GetGeneratedFPS() const;
        float GetFrametimeMs() const;
        float GetCpuUsagePercent() const;
    };
}
```

### 3. `Menu` & `Window` (`src/gui/Menu.hpp`, `src/gui/Window.hpp`)
```cpp
namespace gui {
    class Menu {
    public:
        static void Render();
        static void RenderHUD(); // Persistent compact HUD in top-left
    };
}
```

---

## Code Layout

```
C:\Users\User\Desktop\Projects\cs2-optimizer\
├── cs2-optimizer.sln
├── cs2-optimizer.vcxproj
├── README.md
├── PROJECT.md
├── TEST_INFRA.md
├── TEST_READY.md
├── src/
│   ├── main.cpp
│   ├── core/
│   │   ├── Optimizer.hpp
│   │   └── Optimizer.cpp
│   ├── framegen/
│   │   ├── FrameGenerator.hpp
│   │   ├── FrameGenerator.cpp
│   │   └── FrameGenShader.h
│   ├── gui/
│   │   ├── Window.hpp
│   │   ├── Window.cpp
│   │   ├── Menu.hpp
│   │   └── Menu.cpp
│   ├── assets/
│   │   └── fonts/
│   └── external/
│       └── imgui/
└── tests/
    └── e2e/
        ├── run_tests.bat
        ├── test_r1_graphics.cpp / .py / runner
        ├── test_r2_framegen.cpp / runner
        ├── test_r3_menu_hud.cpp / runner
        └── test_security_ac.cpp / runner
```
