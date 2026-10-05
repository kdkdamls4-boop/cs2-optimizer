#pragma once

#include <string>
#include <vector>

namespace core {

enum class ProfileType {
    TOURNAMENT_ZERO_LATENCY,
    EXTREME_POTATO_BOOST
};

class ConfigGenerator {
public:
    static ConfigGenerator& Get();

    // R5: Generate sub-tick network configuration (cl_net_buffer_ticks 0, rate 1000000, autoexec.cfg)
    bool GenerateSubTickCfg(const std::string& csgoCfgPath, std::string& status);

    // R5: Apply Steam Audio CPU offloading parameters
    // snd_steamaudio_enable_perspective_correction 0, snd_spatialize_lerp 0, snd_headphone_eq 0, voice_always_sample_mic false
    bool ApplySteamAudioOptimizations(const std::string& csgoCfgPath, std::string& status);

    // R5: Restore config defaults (removes cs2_fps_boost.cfg and cleans autoexec.cfg)
    bool RestoreConfigDefaults(const std::string& csgoCfgPath, std::string& status);

    // Unified profile boost generator
    bool GenerateBoostConfig(ProfileType profile, const std::string& csgoCfgPath, std::string& status);

    // Overloads with automatic CFG path resolution
    bool GenerateSubTickCfg(std::string& status);
    bool ApplySteamAudioOptimizations(std::string& status);
    bool RestoreConfigDefaults(std::string& status);

    bool IsConfigInstalled(const std::string& csgoCfgPath = "") const;

private:
    ConfigGenerator() = default;
    ~ConfigGenerator() = default;

    ConfigGenerator(const ConfigGenerator&) = delete;
    ConfigGenerator& operator=(const ConfigGenerator&) = delete;

    std::string ResolveCfgDir(const std::string& overridePath) const;
    bool WriteBoostConfigFile(const std::string& cfgDir, ProfileType profile, std::string& status);
    bool UpdateAutoexec(const std::string& cfgDir, bool remove, std::string& status);
};

} // namespace core

using ConfigGenerator = core::ConfigGenerator;
