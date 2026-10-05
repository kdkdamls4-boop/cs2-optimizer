#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include <unordered_map>
#include <cstdint>

struct HardwareInfo {
    std::string cpu_name;
    unsigned int physical_cores = 0;
    unsigned int logical_threads = 0;
    uint64_t total_ram_mb = 0;
    uint64_t free_ram_mb = 0;
    std::string gpu_name;
    uint32_t gpu_vendor_id = 0;
    uint32_t gpu_device_id = 0;
    bool cs2_running = false;
    unsigned long cs2_pid = 0;
    uint32_t screen_width = 0;
    uint32_t screen_height = 0;
    uint32_t refresh_rate = 0;
    bool is_intel_hybrid = false;
    bool is_amd_ryzen = false;
    std::string hardware_tier = "Standard";
};

enum class ResolutionPreset {
    NATIVE,           // Current desktop resolution
    COMPETITIVE_4_3,  // 1280x960 Stretched
    EXTREME_BOOST,    // 1080x950 Stretched
    POTATO_720P       // 1024x768 Stretched
};

namespace core {

class SystemTimer;
class CpuAffinity;
class MemoryCleaner;
class NetworkOptimizer;
class ConfigGenerator;
class WindowsTweaks;

class Optimizer {
public:
    static Optimizer& Get();

    // Subsystem Accessors
    SystemTimer& GetSystemTimer();
    CpuAffinity& GetCpuAffinity();
    MemoryCleaner& GetMemoryCleaner();
    NetworkOptimizer& GetNetworkOptimizer();
    ConfigGenerator& GetConfigGenerator();
    WindowsTweaks& GetWindowsTweaks();

    // R1.1 & R1.2: Apply 1080x950 resolution, videocfg_hdr_detail -1, shadows/AO off, FSR
    bool ApplyResolution1080x950(std::string& statusMessage);

    // R1.3: Set sv_pure 1 safe Extreme LOD bias (Potato textures)
    bool SetExtremeLOD(bool enable, std::string& statusMessage);

    // R1.4 / R3.1: Restore video configuration to default / backup
    bool RestoreDefaultConfig(std::string& statusMessage);

    // Telemetry & State
    bool IsExtremeLODActive() const;
    bool Is1080x950Active() const;

    // Refresh hardware telemetry
    void RefreshHardwareInfo();
    const HardwareInfo& GetHardwareInfo() const { return hardware_info; }

    // Finds the CS2 game cfg directory (e.g. .../Counter-Strike Global Offensive/game/csgo/cfg)
    std::string FindCs2CfgPath();

    // Finds the CS2 game bin win64 directory (where cs2.exe resides)
    std::string FindCs2ExePath();

    // Generates and writes cs2_fps_boost.cfg into CS2 cfg directory
    bool InstallBoostConfig(std::string& status_message);

    // Optimizes video settings (cs2_video.txt) across all Steam user accounts (disables heavy MSAA, shadows, AO)
    bool OptimizeVideoSettings(std::string& status_message);

    // Restores video settings (cs2_video.txt) from backup
    bool RestoreVideoSettings(std::string& status_message);

    // Formats optimal launch options (defaults to universal clean parameters safe for all PCs)
    std::string GetRecommendedLaunchOptions();

    // Formats universal launch options (works safely on ALL PCs, Intel & AMD without -threads)
    std::string GetUniversalLaunchOptions();

    // Formats adaptive launch options (with optional smart -threads calculation)
    std::string GetAdaptiveLaunchOptions(bool includeThreads = false);

    // Adaptive Resolution presets (Native, 4:3 Competitive 1280x960, 1080x950, Potato 720p)
    bool ApplyResolutionPreset(ResolutionPreset preset, std::string& statusMessage);

    // Hardware tier analysis & smart threading calculation
    std::string GetHardwareTierString() const;
    unsigned int GetOptimalThreadCount() const;

    // Formats clean default launch options
    std::string GetDefaultLaunchOptions();

    // Copies text to Windows clipboard
    bool CopyToClipboard(const std::string& text);

    // Sets CS2 process priority safely without memory manipulation (PROCESS_SET_INFORMATION)
    bool ApplyProcessPriority(std::string& status_message, bool high = true);

    // Configures Windows IFEO registry for cs2.exe priority (permanent, 100% Faceit safe)
    bool SetIfeoPriority(bool high, std::string& status_message);

    // Clears DirectX, Intel, NVIDIA, AMD and Steam shader cache
    bool ClearShaderCache(std::string& status_message);

    // Safely cleans non-critical standby RAM (without touching mouse/system drivers)
    bool CleanStandbyRAM(std::string& status_message);

    // High precision multimedia timer management (timeBeginPeriod / NtSetTimerResolution)
    void EnableHighPrecisionTimer(bool enable);
    bool IsHighPrecisionTimerActive() const { return timer_active; }

    // R2: 0.5 ms System Timer & Dynamic Focus Tracking Facade
    bool SetTimerResolution05ms(bool enable);
    bool IsTimer05msActive() const;
    void StartDynamicFocusTracking(unsigned long targetPid = 0);
    void StopDynamicFocusTracking();
    bool IsGameFocused() const;

    // R3: CPU Core Affinity & Priority Facade
    bool ApplyOptimalCpuAffinity(std::string& status_message);
    bool RestoreDefaultCpuAffinity(std::string& status_message);

    // R4: Memory Cleaner & Auto-ISLC Facade
    bool PurgeStandbyList(std::string& status_message);
    void StartAutoMemoryCleaner(uint64_t thresholdBytes = 1536ULL * 1024 * 1024, uint32_t intervalMs = 30000);
    void StopAutoMemoryCleaner();
    bool IsAutoMemoryCleanerRunning() const;

    // Performs full 1-click optimization
    bool PerformFullBoost(std::string& status_message);

    // R5: Network Stack Facade
    bool DisableNagleAlgorithm(std::string& statusMessage);
    bool RemoveMmcSSNetworkThrottling(std::string& statusMessage);
    bool RestoreNetworkDefaults(std::string& statusMessage);

    // R5: Config Generator Facade
    bool GenerateSubTickCfg(std::string& statusMessage);
    bool ApplySteamAudioOptimizations(std::string& statusMessage);
    bool RestoreConfigDefaults(std::string& statusMessage);

    // R6: Windows Tweaks Facade
    bool DisableGameBarPresence(std::string& statusMessage);
    bool SetWin32PrioritySeparation(uint32_t value, std::string& statusMessage);
    bool SetCoreUnparking(bool disableParking, std::string& statusMessage);
    bool SetDisableFullscreenOptimizations(bool disable, std::string& statusMessage);
    bool RestoreWindowsTweaksDefaults(std::string& statusMessage);

    // R6: High-Level 1-Click Profile Orchestration
    bool ApplyTournamentProfile(std::string& statusMessage);
    bool ApplyExtremePotatoProfile(std::string& statusMessage);
    bool RestoreAllSystemDefaults(std::string& statusMessage);

    // Status tracking for GUI
    bool is_config_installed = false;
    std::string last_status = "";
    std::string detected_cfg_path = "";

private:
    Optimizer();
    ~Optimizer();

    std::string ReadRegistryString(void* hKeyRoot, const std::string& subKey, const std::string& valueName);
    uint32_t ReadRegistryDword(void* hKeyRoot, const std::string& subKey, const std::string& valueName);
    std::vector<std::string> GetSteamLibraryFolders(const std::string& steamPath);
    std::vector<std::filesystem::path> FindAllCs2VideoFiles();
    bool ApplyKeyValuesSettings(const std::filesystem::path& filePath,
                                const std::unordered_map<std::string, std::string>& settingsToApply);
    void CheckActiveSettingsState();
    void DetectGpu();
    void DetectCpu();

    HardwareInfo hardware_info;
    bool timer_active = false;
    bool m_is1080x950Active = false;
    bool m_isExtremeLodActive = false;
};

} // namespace core

using Optimizer = core::Optimizer;
