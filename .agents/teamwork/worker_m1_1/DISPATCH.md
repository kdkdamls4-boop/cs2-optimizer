# Dispatch: Worker M1 (CS2 Video Config & sv_pure 1 Safe Potato LOD Bias)

## Objective
Implement Requirement R1 and Milestone M1 in `C:\Users\User\Desktop\Projects\cs2-optimizer`:
1. **Custom Resolution 1080x950 & Display Mode**:
   - In `src/core/Optimizer.hpp` and `src/core/Optimizer.cpp`, implement `ApplyResolution1080x950(std::string& statusMessage)`.
   - Discover Steam user directory using registry (`HKCU\Software\Valve\Steam\SteamPath`, `HKLM\SOFTWARE\WOW6432Node\Valve\Steam\InstallPath`, and active user `HKCU\Software\Valve\Steam\ActiveProcess\ActiveUser`).
   - Create golden master backup `cs2_video.txt.bak` before any modifications.
   - Set in all user `cs2_video.txt`:
     - `"setting.defaultres" "1080"`
     - `"setting.defaultresheight" "950"`
     - `"setting.fullscreen" "0"`
     - `"setting.coop_fullscreen" "1"`
     - `"setting.nowindowborder" "1"`
     - `"setting.aspectratiomode" "0"` (4:3 stretched mode)
     - `"Autoconfig" "2"`
2. **Complete Lighting & Post-Processing Bypass**:
   - Set `"setting.videocfg_hdr_detail" "-1"` (completely disables heavy HDR passes and bloom).
   - Set `"setting.videocfg_dynamic_shadows" "0"` (disables dynamic character shadows).
   - Set `"setting.videocfg_ao_detail" "0"` (disables ambient occlusion).
   - Set `"setting.videocfg_shadow_quality" "0"`.
   - Set `"setting.shaderquality" "0"`.
3. **Upscaling & Anti-Aliasing**:
   - Set `"setting.videocfg_fsr_detail" "2"` (Quality mode).
   - Set `"setting.msaa_samples" "0"` (disables MSAA to eliminate VRAM choke).
   - Set `"setting.r_csgo_cmaa_enable" "1"` (CMAA2 edge smoothing).
   - Set `"setting.mat_vsync" "0"`.
   - Set `"setting.r_low_latency" "1"`.
   - Preserve existing `VendorID` and `DeviceID`.
4. **sv_pure 1 Safe Potato / Extreme LOD Bias Profile**:
   - Implement `SetExtremeLOD(bool enable, std::string& statusMessage)`.
   - Under NO circumstances touch or modify any `.vpk` files! (Guarantees 100% `sv_pure 1` compliance).
   - Force minimum texture mipmaps in `cs2_video.txt`:
     - `"setting.videocfg_texture_detail" "0"`
     - `"setting.gpu_mem_level" "0"`
     - `"setting.r_texturefilteringquality" "0"`
   - Append/update engine low-LOD parameters in game config `cs2_fps_boost.cfg`:
     - `r_lod "2"`
     - `r_rootlod "2"`
     - `r_player_visibility_mode "0"`
     - `cl_player_model_custom_texture "0"`
   - Handle Intel driver registry parameters under `HKLM\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\0000` (`TextureLODBias`, `MipMapDetail`) if administrator privileges are present, or fallback gracefully with a status note.
5. **Config Restoration**:
   - Implement `RestoreDefaultConfig(std::string& statusMessage)` to restore `cs2_video.txt` from `.bak` and reset LOD tweaks.
6. **Telemetry & Query Methods**:
   - Implement `IsExtremeLODActive()` and `Is1080x950Active()`.
7. **Write Ownership**:
   - Exclusively owns: `src/core/Optimizer.hpp` and `src/core/Optimizer.cpp`.
   - Do NOT touch other files.

## MANDATORY INTEGRITY WARNING
DO NOT CHEAT. All implementations must be genuine. DO NOT hardcode test results, create dummy/facade implementations, or circumvent the intended task. A teamwork_preview_auditor will independently verify your work. Integrity violations WILL be detected and your work WILL be rejected.

## Input Information
- Authoritative User Request: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\ORIGINAL_REQUEST.md`
- Project Blueprint: `C:\Users\User\Desktop\Projects\cs2-optimizer\PROJECT.md`
- SpecMiner Technical Report: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\specminer_survey_2\handoff.md`
- Explorer Survey Report: `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\explorer_survey_1\handoff.md`

## Build & Test Verification
Run MSBuild in Release x64 to verify 0 errors:
`msbuild cs2-optimizer.vcxproj /p:Configuration=Release /p:Platform=x64 /nologo /v:m`

## Output Requirements
Write `handoff.md` in `C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1_1` detailing all changes made, MSBuild compilation results, and verification steps.


## 2026-10-05T10:43:06Z
Received dispatch from orchestrator (ee98d1c7-1bdb-4610-aa5e-852b665d9b35):
You are Worker M1 for project cs2-optimizer.
Your working directory is: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1_1
Implement Requirement R1 and Milestone M1:
- Exclusive file ownership: src/core/Optimizer.hpp and src/core/Optimizer.cpp.
- Add ApplyResolution1080x950, videocfg_hdr_detail -1, shadows/AO off, FSR, CMAA2.
- Add SetExtremeLOD (safe potato LOD bias via native engine parameters + cfg + driver registry, 0% .vpk modification, 100% sv_pure 1 safe).
- Add RestoreDefaultConfig, IsExtremeLODActive, Is1080x950Active.
- Verify build with MSBuild (Release x64).
Write your handoff report to: C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\worker_m1_1\handoff.md
Send a message back to the orchestrator when complete.
