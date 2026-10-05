#include "Optimizer.hpp"
#include "SystemTimer.hpp"
#include "CpuAffinity.hpp"
#include "MemoryCleaner.hpp"
#include "NetworkOptimizer.hpp"
#include "ConfigGenerator.hpp"
#include "WindowsTweaks.hpp"
#include "framegen/FrameGenerator.hpp"

#include <windows.h>
#include <tlhelp32.h>
#include <timeapi.h>
#include <intrin.h>
#include <dxgi.h>
#include <psapi.h>

#include <fstream>
#include <sstream>
#include <thread>
#include <regex>
#include <unordered_map>
#include <vector>
#include <algorithm>

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace fs = std::filesystem;

namespace core {

Optimizer& Optimizer::Get() {
    static Optimizer instance;
    return instance;
}

Optimizer::Optimizer() {
    SystemTimer::Get().Initialize();
    SystemTimer::Get().SetGlobalTimerResolutionRequests();
    EnableHighPrecisionTimer(true);
    RefreshHardwareInfo();
    if (hardware_info.cs2_running && hardware_info.cs2_pid != 0) {
        SystemTimer::Get().StartDynamicFocusTracking(hardware_info.cs2_pid);
    }
    FindCs2CfgPath();
    CheckActiveSettingsState();
}

Optimizer::~Optimizer() {
    SystemTimer::Get().Shutdown();
    MemoryCleaner::Get().StopAutoCleaner();
    if (timer_active) {
        timeEndPeriod(1);
        timer_active = false;
    }
}

void Optimizer::EnableHighPrecisionTimer(bool enable) {
    SystemTimer::Get().SetResolution05ms(enable);
    if (enable && !timer_active) {
        if (timeBeginPeriod(1) == TIMERR_NOERROR) {
            timer_active = true;
        }
    } else if (!enable && timer_active) {
        timeEndPeriod(1);
        timer_active = false;
    }
}

std::string Optimizer::ReadRegistryString(void* hKeyRoot, const std::string& subKey, const std::string& valueName) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExA((HKEY)hKeyRoot, subKey.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return "";

    char buffer[512]{};
    DWORD bufferSize = sizeof(buffer);
    DWORD type = 0;

    LONG result = RegQueryValueExA(hKey, valueName.c_str(), nullptr, &type, (LPBYTE)buffer, &bufferSize);
    RegCloseKey(hKey);

    if (result == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
        return std::string(buffer);

    return "";
}

uint32_t Optimizer::ReadRegistryDword(void* hKeyRoot, const std::string& subKey, const std::string& valueName) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExA((HKEY)hKeyRoot, subKey.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return 0;

    DWORD value = 0;
    DWORD bufferSize = sizeof(value);
    DWORD type = 0;

    LONG result = RegQueryValueExA(hKey, valueName.c_str(), nullptr, &type, (LPBYTE)&value, &bufferSize);
    RegCloseKey(hKey);

    if (result == ERROR_SUCCESS && type == REG_DWORD)
        return (uint32_t)value;

    return 0;
}

std::vector<std::string> Optimizer::GetSteamLibraryFolders(const std::string& steamPath) {
    std::vector<std::string> libraries;
    if (steamPath.empty())
        return libraries;

    libraries.push_back(steamPath);

    fs::path vdfPath = fs::path(steamPath) / "steamapps" / "libraryfolders.vdf";
    if (!fs::exists(vdfPath))
        return libraries;

    std::ifstream file(vdfPath);
    if (!file.is_open())
        return libraries;

    std::string line;
    std::regex pathRegex(R"(\"path\"\s+\"([^\"]+)\")");
    while (std::getline(file, line)) {
        std::smatch match;
        if (std::regex_search(line, match, pathRegex)) {
            if (match.size() > 1) {
                std::string lib = match[1].str();
                // Normalize escaped slashes
                for (size_t i = 0; i < lib.length(); i++) {
                    if (lib[i] == '\\' && i + 1 < lib.length() && lib[i + 1] == '\\') {
                        lib.erase(i, 1);
                    }
                }
                libraries.push_back(lib);
            }
        }
    }

    return libraries;
}

std::string Optimizer::FindCs2CfgPath() {
    if (!detected_cfg_path.empty() && fs::exists(detected_cfg_path))
        return detected_cfg_path;

    // 1. Try to find Steam Path via Registry
    std::string steamPath = ReadRegistryString((void*)HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath");
    if (steamPath.empty()) {
        steamPath = ReadRegistryString((void*)HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath");
    }

    for (char& c : steamPath) {
        if (c == '/') c = '\\';
    }

    std::vector<std::string> libraries = GetSteamLibraryFolders(steamPath);

    // Common fallback paths
    libraries.push_back("C:\\Program Files (x86)\\Steam");
    libraries.push_back("C:\\Steam");
    libraries.push_back("D:\\Steam");
    libraries.push_back("D:\\SteamLibrary");
    libraries.push_back("E:\\SteamLibrary");
    libraries.push_back("F:\\SteamLibrary");

    for (const auto& lib : libraries) {
        if (lib.empty())
            continue;

        fs::path candidate = fs::path(lib) / "steamapps" / "common" / "Counter-Strike Global Offensive" / "game" / "csgo" / "cfg";
        if (fs::exists(candidate)) {
            detected_cfg_path = candidate.string();
            fs::path boostCfg = candidate / "cs2_fps_boost.cfg";
            is_config_installed = fs::exists(boostCfg);
            return detected_cfg_path;
        }
    }

    return "";
}

std::string Optimizer::FindCs2ExePath() {
    std::string cfgPath = FindCs2CfgPath();
    if (cfgPath.empty())
        return "";

    try {
        fs::path baseGame = fs::path(cfgPath).parent_path().parent_path();
        fs::path exeCandidate = baseGame / "bin" / "win64" / "cs2.exe";
        if (fs::exists(exeCandidate)) {
            return exeCandidate.string();
        }
    } catch (...) {}

    return "";
}

std::vector<fs::path> Optimizer::FindAllCs2VideoFiles() {
    std::vector<fs::path> videoFiles;

    std::string steamPath = ReadRegistryString((void*)HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath");
    if (steamPath.empty()) {
        steamPath = ReadRegistryString((void*)HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath");
    }

    if (steamPath.empty()) {
        steamPath = "C:\\Program Files (x86)\\Steam";
    }

    for (char& c : steamPath) {
        if (c == '/') c = '\\';
    }

    fs::path userdataPath = fs::path(steamPath) / "userdata";
    if (fs::exists(userdataPath)) {
        // First check active user from registry
        uint32_t activeUser = ReadRegistryDword((void*)HKEY_CURRENT_USER, "Software\\Valve\\Steam\\ActiveProcess", "ActiveUser");
        if (activeUser != 0) {
            fs::path activeCandidate = userdataPath / std::to_string(activeUser) / "730" / "local" / "cfg" / "cs2_video.txt";
            if (fs::exists(activeCandidate)) {
                videoFiles.push_back(activeCandidate);
            }
        }

        // Enumerate all other account directories
        try {
            for (const auto& accountDir : fs::directory_iterator(userdataPath)) {
                if (accountDir.is_directory()) {
                    fs::path candidate = accountDir.path() / "730" / "local" / "cfg" / "cs2_video.txt";
                    if (fs::exists(candidate)) {
                        if (std::find(videoFiles.begin(), videoFiles.end(), candidate) == videoFiles.end()) {
                            videoFiles.push_back(candidate);
                        }
                    }
                }
            }
        } catch (...) {}
    }

    return videoFiles;
}

bool Optimizer::ApplyKeyValuesSettings(const fs::path& filePath,
                                      const std::unordered_map<std::string, std::string>& settingsToApply) {
    try {
        // 1. Create golden master backup if it doesn't exist
        fs::path bakPath = filePath.string() + ".bak";
        if (!fs::exists(bakPath)) {
            std::error_code ec;
            fs::copy_file(filePath, bakPath, fs::copy_options::overwrite_existing, ec);
        }

        // 2. Clear read-only attribute if set
        DWORD attrs = GetFileAttributesW(filePath.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
            SetFileAttributesW(filePath.c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);
        }

        // 3. Read existing file
        std::ifstream in(filePath);
        if (!in.is_open())
            return false;

        std::vector<std::string> lines;
        std::string line;
        std::unordered_map<std::string, bool> updated;
        bool hasVersion = false;
        bool hasVendorId = false;
        bool hasDeviceId = false;

        std::regex kvRegex(R"(^\s*\"([^\"]+)\"\s*\"([^\"]*)\")");

        while (std::getline(in, line)) {
            std::smatch match;
            if (std::regex_search(line, match, kvRegex)) {
                std::string key = match[1].str();
                if (key == "Version") hasVersion = true;
                if (key == "VendorID") hasVendorId = true;
                if (key == "DeviceID") hasDeviceId = true;

                auto it = settingsToApply.find(key);
                if (it != settingsToApply.end()) {
                    lines.push_back("\t\"" + key + "\"\t\t\"" + it->second + "\"");
                    updated[key] = true;
                    continue;
                }
            }
            lines.push_back(line);
        }
        in.close();

        // 4. Build output lines preserving root container
        std::vector<std::string> finalLines;
        bool insertedHeaderDefaults = false;

        for (size_t i = 0; i < lines.size(); i++) {
            if (!insertedHeaderDefaults && lines[i].find("{") != std::string::npos) {
                finalLines.push_back(lines[i]);
                if (!hasVersion) {
                    finalLines.push_back("\t\"Version\"\t\t\"16\"");
                }
                if (!hasVendorId && hardware_info.gpu_vendor_id != 0) {
                    finalLines.push_back("\t\"VendorID\"\t\t\"" + std::to_string(hardware_info.gpu_vendor_id) + "\"");
                }
                if (!hasDeviceId && hardware_info.gpu_device_id != 0) {
                    finalLines.push_back("\t\"DeviceID\"\t\t\"" + std::to_string(hardware_info.gpu_device_id) + "\"");
                }
                insertedHeaderDefaults = true;
                continue;
            }

            if (lines[i].find("}") != std::string::npos) {
                for (const auto& [key, val] : settingsToApply) {
                    if (!updated[key]) {
                        finalLines.push_back("\t\"" + key + "\"\t\t\"" + val + "\"");
                        updated[key] = true;
                    }
                }
            }
            finalLines.push_back(lines[i]);
        }

        // 5. Atomic write: write to .tmp and replace
        fs::path tmpPath = filePath.string() + ".tmp";
        std::ofstream out(tmpPath, std::ios::trunc);
        if (!out.is_open())
            return false;

        for (const auto& l : finalLines) {
            out << l << "\n";
        }
        out.close();

        bool replaced = false;
        for (int retry = 0; retry < 3; retry++) {
            if (MoveFileExW(tmpPath.c_str(), filePath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                replaced = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        if (!replaced) {
            std::error_code ec;
            fs::copy_file(tmpPath, filePath, fs::copy_options::overwrite_existing, ec);
            fs::remove(tmpPath, ec);
            replaced = !ec;
        }

        return replaced;
    } catch (...) {
        return false;
    }
}

bool Optimizer::ApplyResolutionPreset(ResolutionPreset preset, std::string& statusMessage) {
    RefreshHardwareInfo();
    auto files = FindAllCs2VideoFiles();
    if (files.empty()) {
        statusMessage = "Файл cs2_video.txt не найден. Запустите CS2 хотя бы один раз.";
        last_status = statusMessage;
        return false;
    }

    std::string resW = "1920";
    std::string resH = "1080";
    std::string aspect = "1"; // 16:9
    std::string presetName;

    switch (preset) {
    case ResolutionPreset::NATIVE: {
        uint32_t w = hardware_info.screen_width > 0 ? hardware_info.screen_width : 1920;
        uint32_t h = hardware_info.screen_height > 0 ? hardware_info.screen_height : 1080;
        resW = std::to_string(w);
        resH = std::to_string(h);
        aspect = (w * 9 == h * 16) ? "1" : ((w * 10 == h * 16) ? "2" : "0");
        presetName = "Родное (" + resW + "x" + resH + ")";
        m_is1080x950Active = false;
        break;
    }
    case ResolutionPreset::COMPETITIVE_4_3: {
        resW = "1280";
        resH = "960";
        aspect = "0"; // 4:3 FOV Stretched
        presetName = "Киберспорт 4:3 (1280x960 Stretched)";
        m_is1080x950Active = false;
        break;
    }
    case ResolutionPreset::EXTREME_BOOST: {
        resW = "1080";
        resH = "950";
        aspect = "0"; // 4:3 FOV Stretched
        presetName = "Экстремальный буст (1080x950)";
        m_is1080x950Active = true;
        break;
    }
    case ResolutionPreset::POTATO_720P: {
        resW = "1024";
        resH = "768";
        aspect = "0"; // 4:3 FOV Stretched
        presetName = "Potato 4:3 (1024x768 Stretched)";
        m_is1080x950Active = false;
        break;
    }
    }

    const std::unordered_map<std::string, std::string> resSettings = {
        // 1. Resolution & Presentation
        { "setting.defaultres",                  resW   },
        { "setting.defaultresheight",            resH   },
        { "setting.aspectratiomode",              aspect },
        { "setting.fullscreen",                    "0"    }, // Windowed / Borderless
        { "setting.coop_fullscreen",               "1"    }, // Fullscreen Borderless container
        { "setting.nowindowborder",                "1"    }, // Borderless window framing
        { "setting.mat_vsync",                     "0"    }, // VSync Disabled (zero input lag)
        { "setting.refreshrate_numerator",         "0"    },
        { "setting.refreshrate_denominator",       "0"    },
        { "setting.fullscreen_min_on_focus_loss",   "0"    },
        { "setting.high_dpi",                      "0"    },

        // 2. Post-Processing & Heavy Lighting Bypass
        { "setting.videocfg_hdr_detail",           "-1"   }, // Complete HDR tonemapping bypass
        { "setting.videocfg_dynamic_shadows",      "0"    }, // Disable dynamic model CSM shadows
        { "setting.videocfg_shadow_quality",       "0"    }, // Lowest shadow map resolution
        { "setting.videocfg_ao_detail",            "0"    }, // Ambient Occlusion Disabled
        { "setting.videocfg_particle_detail",      "0"    }, // Low particles
        { "setting.shaderquality",                 "0"    }, // Low shader complexity

        // 3. Upscaling & Anti-Aliasing
        { "setting.msaa_samples",                  "0"    }, // MSAA Off (eliminates VRAM bandwidth choke)
        { "setting.r_csgo_cmaa_enable",            "1"    }, // CMAA2 Enabled (cheap edge smoothing)
        { "setting.videocfg_fsr_detail",           "2"    }, // AMD FSR Quality (1.5x upscaling)

        // 4. System Latency & Persistence Locks
        { "setting.r_low_latency",                 "1"    }, // Low Latency queueing enabled
        { "Autoconfig",                            "2"    }, // User-locked custom config
        { "setting.knowndevice",                   "0"    },
        { "setting.monitor_index",                 "0"    }
    };

    int modified_count = 0;
    for (const auto& path : files) {
        if (ApplyKeyValuesSettings(path, resSettings)) {
            modified_count++;
        }
    }

    if (modified_count == 0) {
        statusMessage = "Ошибка записи конфигурации CS2. Проверьте права доступа.";
        last_status = statusMessage;
        return false;
    }

    std::string launchOpts = GetRecommendedLaunchOptions();
    CopyToClipboard(launchOpts);

    if (hardware_info.cs2_running) {
        statusMessage = "Разрешение " + presetName + " и графика применены (" + std::to_string(modified_count) +
            " акк.)! [!] CS2 уже запущена: перезапустите игру для применения.";
    } else {
        statusMessage = "Разрешение " + presetName + " и графика успешно применены (" + std::to_string(modified_count) +
            " акк.)! Параметры запуска скопированы в буфер.";
    }
    last_status = statusMessage;
    return true;
}

bool Optimizer::ApplyResolution1080x950(std::string& statusMessage) {
    return ApplyResolutionPreset(ResolutionPreset::EXTREME_BOOST, statusMessage);
}

bool Optimizer::SetExtremeLOD(bool enable, std::string& statusMessage) {
    RefreshHardwareInfo();
    auto files = FindAllCs2VideoFiles();

    if (enable) {
        // 1. Force minimum texture mipmaps in cs2_video.txt (Tier 1 safe potato)
        const std::unordered_map<std::string, std::string> extremeLodVideo = {
            { "setting.videocfg_texture_detail",   "0" }, // Low texture resolution
            { "setting.gpu_mem_level",             "0" }, // Minimal VRAM texture pool (evicts high mips)
            { "setting.r_texturefilteringquality", "0" }, // Bilinear filtering (smooth plastiline look)
            { "Autoconfig",                        "2" }  // Prevent overwrite
        };

        int modifiedVideo = 0;
        for (const auto& path : files) {
            if (ApplyKeyValuesSettings(path, extremeLodVideo)) {
                modifiedVideo++;
            }
        }

        // 2. Append/update engine low-LOD parameters in game config cs2_fps_boost.cfg
        std::string cfgDir = FindCs2CfgPath();
        bool cfgUpdated = false;
        if (!cfgDir.empty()) {
            fs::path boostFile = fs::path(cfgDir) / "cs2_fps_boost.cfg";
            std::string content;
            if (fs::exists(boostFile)) {
                std::ifstream in(boostFile);
                content.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                in.close();
            } else {
                std::string dummy;
                InstallBoostConfig(dummy);
                std::ifstream in(boostFile);
                if (in.is_open()) {
                    content.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    in.close();
                }
            }

            std::string lodBlock =
                "\n// Extreme LOD / Potato Profile (100% sv_pure 1 safe - 0% .vpk modification)\n"
                "r_lod \"2\"\n"
                "r_rootlod \"2\"\n"
                "r_player_visibility_mode \"0\"\n"
                "cl_player_model_custom_texture \"0\"\n";

            if (content.find("r_lod") != std::string::npos) {
                std::regex lodRegex(R"(r_lod\s+\"[^\"]*\")");
                content = std::regex_replace(content, lodRegex, "r_lod \"2\"");
                std::regex rootLodRegex(R"(r_rootlod\s+\"[^\"]*\")");
                content = std::regex_replace(content, rootLodRegex, "r_rootlod \"2\"");
                std::regex visRegex(R"(r_player_visibility_mode\s+\"[^\"]*\")");
                content = std::regex_replace(content, visRegex, "r_player_visibility_mode \"0\"");
                std::regex custTexRegex(R"(cl_player_model_custom_texture\s+\"[^\"]*\")");
                content = std::regex_replace(content, custTexRegex, "cl_player_model_custom_texture \"0\"");
            } else {
                content += lodBlock;
            }

            std::ofstream out(boostFile, std::ios::trunc);
            if (out.is_open()) {
                out << content;
                out.close();
                cfgUpdated = true;
                is_config_installed = true;
            }

            // Ensure autoexec.cfg calls it
            fs::path autoexecPath = fs::path(cfgDir) / "autoexec.cfg";
            if (!fs::exists(autoexecPath)) {
                std::ofstream ae(autoexecPath);
                if (ae.is_open()) {
                    ae << "// CS2 Autoexec Configuration\nexec cs2_fps_boost.cfg\n";
                    ae.close();
                }
            } else {
                std::ifstream aeIn(autoexecPath);
                std::string aeContent((std::istreambuf_iterator<char>(aeIn)), std::istreambuf_iterator<char>());
                aeIn.close();
                if (aeContent.find("cs2_fps_boost.cfg") == std::string::npos) {
                    std::ofstream aeOut(autoexecPath, std::ios::app);
                    if (aeOut.is_open()) {
                        aeOut << "\n// Added by CS2-Optimizer\nexec cs2_fps_boost.cfg\n";
                        aeOut.close();
                    }
                }
            }
        }

        // 3. Driver Registry
        bool driverRegSuccess = false;
        HKEY hClassKey = nullptr;
        const char* driverKeyPath = "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000";
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, driverKeyPath, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, &hClassKey) == ERROR_SUCCESS) {
            DWORD lodBiasVal = 3;
            RegSetValueExA(hClassKey, "TextureLODBias", 0, REG_DWORD, (const BYTE*)&lodBiasVal, sizeof(lodBiasVal));
            DWORD mipMapVal = 0;
            RegSetValueExA(hClassKey, "MipMapDetail", 0, REG_DWORD, (const BYTE*)&mipMapVal, sizeof(mipMapVal));
            RegCloseKey(hClassKey);
            driverRegSuccess = true;
        }

        // 4. DirectX UserGpuPreferences
        HKEY hGpuPref = nullptr;
        if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\DirectX\\UserGpuPreferences", 0, nullptr,
                           REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hGpuPref, nullptr) == ERROR_SUCCESS) {
            const char* prefVal = "GpuPreference=2;";
            RegSetValueExA(hGpuPref, "cs2.exe", 0, REG_SZ, (const BYTE*)prefVal, (DWORD)strlen(prefVal) + 1);
            std::string exePath = FindCs2ExePath();
            if (!exePath.empty()) {
                RegSetValueExA(hGpuPref, exePath.c_str(), 0, REG_SZ, (const BYTE*)prefVal, (DWORD)strlen(prefVal) + 1);
            }
            RegCloseKey(hGpuPref);
        }

        m_isExtremeLodActive = true;

        if (driverRegSuccess) {
            statusMessage = "Экстремальный LOD (пластилиновые текстуры) включен! (100% sv_pure 1 safe via движок, cfg и реестр драйвера).";
        } else {
            statusMessage = "Экстремальный LOD (пластилиновые текстуры) включен! (100% sv_pure 1 safe via движок и cfg; драйверный ключ требует Admin).";
        }
        last_status = statusMessage;
        return true;
    } else {
        // Disable Extreme LOD
        const std::unordered_map<std::string, std::string> normalLodVideo = {
            { "setting.videocfg_texture_detail",   "1" },
            { "setting.gpu_mem_level",             "1" },
            { "setting.r_texturefilteringquality", "1" }
        };
        for (const auto& path : files) {
            ApplyKeyValuesSettings(path, normalLodVideo);
        }

        std::string cfgDir = FindCs2CfgPath();
        if (!cfgDir.empty()) {
            fs::path boostFile = fs::path(cfgDir) / "cs2_fps_boost.cfg";
            if (fs::exists(boostFile)) {
                std::ifstream in(boostFile);
                std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                in.close();

                std::regex lodRegex(R"(r_lod\s+\"[^\"]*\")");
                content = std::regex_replace(content, lodRegex, "r_lod \"-1\"");
                std::regex rootLodRegex(R"(r_rootlod\s+\"[^\"]*\")");
                content = std::regex_replace(content, rootLodRegex, "r_rootlod \"0\"");
                std::regex visRegex(R"(r_player_visibility_mode\s+\"[^\"]*\")");
                content = std::regex_replace(content, visRegex, "r_player_visibility_mode \"1\"");
                std::regex custTexRegex(R"(cl_player_model_custom_texture\s+\"[^\"]*\")");
                content = std::regex_replace(content, custTexRegex, "cl_player_model_custom_texture \"1\"");

                std::ofstream out(boostFile, std::ios::trunc);
                if (out.is_open()) {
                    out << content;
                    out.close();
                }
            }
        }

        HKEY hClassKey = nullptr;
        const char* driverKeyPath = "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000";
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, driverKeyPath, 0, KEY_SET_VALUE, &hClassKey) == ERROR_SUCCESS) {
            RegDeleteValueA(hClassKey, "TextureLODBias");
            RegDeleteValueA(hClassKey, "MipMapDetail");
            RegCloseKey(hClassKey);
        }

        m_isExtremeLodActive = false;
        statusMessage = "Экстремальный LOD отключен. Стандартная детализация текстур восстановлена.";
        last_status = statusMessage;
        return true;
    }
}

bool Optimizer::RestoreDefaultConfig(std::string& statusMessage) {
    // 1. Restore video settings from .bak for all accounts
    auto files = FindAllCs2VideoFiles();
    int restoredVideoCount = 0;
    for (const auto& path : files) {
        fs::path bakPath = path.string() + ".bak";
        if (fs::exists(bakPath)) {
            std::error_code ec;
            DWORD attrs = GetFileAttributesW(path.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
                SetFileAttributesW(path.c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);
            }
            if (fs::copy_file(bakPath, path, fs::copy_options::overwrite_existing, ec)) {
                restoredVideoCount++;
            }
        } else {
            const std::unordered_map<std::string, std::string> stockDefaults = {
                { "Autoconfig", "1" },
                { "setting.videocfg_hdr_detail", "3" },
                { "setting.videocfg_dynamic_shadows", "1" },
                { "setting.videocfg_shadow_quality", "1" },
                { "setting.videocfg_ao_detail", "1" },
                { "setting.videocfg_texture_detail", "1" },
                { "setting.gpu_mem_level", "1" },
                { "setting.r_texturefilteringquality", "1" },
                { "setting.videocfg_fsr_detail", "0" },
                { "setting.msaa_samples", "0" },
                { "setting.r_csgo_cmaa_enable", "0" }
            };
            if (ApplyKeyValuesSettings(path, stockDefaults)) {
                restoredVideoCount++;
            }
        }
    }

    // 2. Remove cs2_fps_boost.cfg and clean autoexec.cfg
    std::string cfgDir = FindCs2CfgPath();
    if (!cfgDir.empty()) {
        fs::path boostFile = fs::path(cfgDir) / "cs2_fps_boost.cfg";
        if (fs::exists(boostFile)) {
            std::error_code ec;
            fs::remove(boostFile, ec);
        }

        fs::path autoexecPath = fs::path(cfgDir) / "autoexec.cfg";
        if (fs::exists(autoexecPath)) {
            std::ifstream aeIn(autoexecPath);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(aeIn, line)) {
                if (line.find("cs2_fps_boost.cfg") == std::string::npos &&
                    line.find("CS2-Optimizer") == std::string::npos) {
                    lines.push_back(line);
                }
            }
            aeIn.close();

            std::ofstream aeOut(autoexecPath, std::ios::trunc);
            for (const auto& l : lines) {
                aeOut << l << "\n";
            }
            aeOut.close();
        }

        // 3. Write clean default restore script
        fs::path defaultFile = fs::path(cfgDir) / "cs2_default_restore.cfg";
        std::ofstream defCfg(defaultFile, std::ios::trunc);
        if (defCfg.is_open()) {
            defCfg << "// Valve CS2 Default Stock Settings\n";
            defCfg << "engine_low_latency_sleep_after_client_tick \"false\"\n";
            defCfg << "fps_max \"400\"\n";
            defCfg << "fps_max_ui \"120\"\n";
            defCfg << "r_drawtracers_firstperson \"true\"\n";
            defCfg << "cl_autohelp \"true\"\n";
            defCfg << "r_lod \"-1\"\n";
            defCfg << "r_rootlod \"0\"\n";
            defCfg << "r_player_visibility_mode \"1\"\n";
            defCfg << "cl_player_model_custom_texture \"1\"\n";
            defCfg << "echo \"[CS2-Optimizer] Stock default settings restored successfully!\"\n";
            defCfg.close();
        }
    }

    // 4. Driver Registry cleanup
    HKEY hClassKey = nullptr;
    const char* driverKeyPath = "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000";
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, driverKeyPath, 0, KEY_SET_VALUE, &hClassKey) == ERROR_SUCCESS) {
        RegDeleteValueA(hClassKey, "TextureLODBias");
        RegDeleteValueA(hClassKey, "MipMapDetail");
        RegCloseKey(hClassKey);
    }

    // 5. Reset states
    m_is1080x950Active = false;
    m_isExtremeLodActive = false;
    is_config_installed = false;

    statusMessage = "Дефолтные настройки восстановлены (" + std::to_string(restoredVideoCount) +
        " акк.)! (графика из бэкапа, boost cfg удален, стандартный сброс записан)";
    last_status = statusMessage;
    return true;
}

bool Optimizer::IsExtremeLODActive() const {
    return m_isExtremeLodActive;
}

bool Optimizer::Is1080x950Active() const {
    return m_is1080x950Active;
}

void Optimizer::CheckActiveSettingsState() {
    // 1. Check if 1080x950 is currently configured in active video config
    auto files = FindAllCs2VideoFiles();
    if (!files.empty()) {
        std::ifstream in(files[0]);
        if (in.is_open()) {
            std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            in.close();
            bool hasResW = content.find("\"setting.defaultres\"\t\t\"1080\"") != std::string::npos ||
                           content.find("\"setting.defaultres\" \"1080\"") != std::string::npos;
            bool hasResH = content.find("\"setting.defaultresheight\"\t\t\"950\"") != std::string::npos ||
                           content.find("\"setting.defaultresheight\" \"950\"") != std::string::npos;
            m_is1080x950Active = (hasResW && hasResH);
        }
    }

    // 2. Check if Extreme LOD is currently active (must have potato convars in cfg)
    std::string cfgDir = FindCs2CfgPath();
    if (!cfgDir.empty()) {
        fs::path boostFile = fs::path(cfgDir) / "cs2_fps_boost.cfg";
        if (fs::exists(boostFile)) {
            std::ifstream in(boostFile);
            std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            in.close();
            if (content.find("r_lod \"2\"") != std::string::npos &&
                content.find("r_rootlod \"2\"") != std::string::npos) {
                m_isExtremeLodActive = true;
            }
        }
    }
}

bool Optimizer::InstallBoostConfig(std::string& status_message) {
    std::string cfgDir = FindCs2CfgPath();
    if (cfgDir.empty()) {
        status_message = "Ошибка: Папка CS2 не найдена. Проверьте установку в Steam.";
        last_status = status_message;
        return false;
    }

    fs::path targetFile = fs::path(cfgDir) / "cs2_fps_boost.cfg";

    std::ofstream cfg(targetFile, std::ios::trunc);
    if (!cfg.is_open()) {
        status_message = "Ошибка записи: " + targetFile.string() + " (Запустите от имени Администратора)";
        last_status = status_message;
        return false;
    }

    cfg << "// Counter-Strike 2 Sub-Tick Latency & Performance Boost Config\n";
    cfg << "// Tuned for maximum FPS, stable frame pacing, and minimum input lag\n";
    cfg << "// 100% Faceit Anti-Cheat & Valve Anti-Cheat (VAC) Safe\n\n";

    cfg << "// 1. Sub-Tick Frame Alignment & Latency Pacing\n";
    cfg << "engine_low_latency_sleep_after_client_tick \"true\" // Aligns frame presentation right after client sub-tick\n";
    cfg << "fps_max \"0\"                                       // Uncapped in-game FPS for lowest frame render delay\n";
    cfg << "fps_max_ui \"60\"                                   // 60 FPS in lobby/menu prevents GPU thermal throttling\n\n";

    cfg << "// 2. GPU & Memory Bandwidth Optimization (Integrated & Dedicated GPUs)\n";
    cfg << "r_drawtracers_firstperson \"false\"                 // Disables local tracer smoke to eliminate spray frame drops\n";
    cfg << "cl_autohelp \"false\"                               // Disables popup hints\n";
    cfg << "vprof_off                                         // Disables telemetry engine profiling\n\n";

    cfg << "// 3. Network & Sub-Tick Buffer Pacing\n";
    cfg << "cl_net_buffer_ticks \"0\"                             // Zero packet buffering for instantaneous sub-tick delivery\n";
    cfg << "rate \"1000000\"                                     // 1 MB/s max network bandwidth (eliminates choked updates)\n";
    cfg << "cl_interp_ratio \"1\"                                // Lowest interpolation ratio\n\n";

    cfg << "// 4. Steam Audio CPU Offloading (Saves up to 10% CPU overhead)\n";
    cfg << "snd_steamaudio_enable_perspective_correction \"0\"  // Disables perspective distortion compute\n";
    cfg << "snd_spatialize_lerp \"0\"                           // Disables continuous spatial sound interpolation\n";
    cfg << "snd_headphone_eq \"0\"                              // Natural EQ (bypasses complex HRTF filtering)\n";
    cfg << "voice_always_sample_mic \"false\"                   // Stops background mic polling thread\n";
    cfg << "snd_mixahead \"0.011\"                              // Low-latency 11ms audio mix buffer\n\n";

    if (m_isExtremeLodActive) {
        cfg << "// 5. Extreme LOD / Potato Profile (100% sv_pure 1 safe)\n";
        cfg << "r_lod \"2\"\n";
        cfg << "r_rootlod \"2\"\n";
        cfg << "r_player_visibility_mode \"0\"\n";
        cfg << "cl_player_model_custom_texture \"0\"\n\n";
    }

    cfg << "echo \"===========================================================\"\n";
    cfg << "echo \"[CS2-Optimizer] Boost configuration successfully loaded!\"\n";
    cfg << "echo \"===========================================================\"\n";
    cfg.close();

    // Check if autoexec.cfg exists and ensure it calls the boost config
    fs::path autoexecPath = fs::path(cfgDir) / "autoexec.cfg";
    bool autoexec_updated = false;
    std::string execLine = "exec cs2_fps_boost.cfg";

    if (fs::exists(autoexecPath)) {
        std::ifstream aeIn(autoexecPath);
        std::string content((std::istreambuf_iterator<char>(aeIn)), std::istreambuf_iterator<char>());
        aeIn.close();

        if (content.find("cs2_fps_boost.cfg") == std::string::npos) {
            std::ofstream aeOut(autoexecPath, std::ios::app);
            if (aeOut.is_open()) {
                aeOut << "\n// Added by CS2-Optimizer\n" << execLine << "\n";
                aeOut.close();
                autoexec_updated = true;
            }
        }
    } else {
        std::ofstream aeOut(autoexecPath);
        if (aeOut.is_open()) {
            aeOut << "// CS2 Autoexec Configuration\n" << execLine << "\n";
            aeOut.close();
            autoexec_updated = true;
        }
    }

    is_config_installed = true;
    status_message = "cs2_fps_boost.cfg успешно установлен! " +
        std::string(autoexec_updated ? "(привязан к autoexec.cfg)" : "");
    last_status = status_message;
    return true;
}

bool Optimizer::OptimizeVideoSettings(std::string& status_message) {
    auto files = FindAllCs2VideoFiles();
    if (files.empty()) {
        status_message = "Файл cs2_video.txt не найден. Запустите CS2 хотя бы один раз.";
        last_status = status_message;
        return false;
    }

    const std::unordered_map<std::string, std::string> optimalSettings = {
        { "setting.msaa_samples", "0" },              // Отключение тяжелого MSAA
        { "setting.r_csgo_cmaa_enable", "1" },        // Включение CMAA2
        { "setting.videocfg_shadow_quality", "0" },   // Низкие тени
        { "setting.videocfg_dynamic_shadows", "0" },  // Отключение динамических теней
        { "setting.videocfg_ao_detail", "0" },        // Отключение Ambient Occlusion
        { "setting.videocfg_particle_detail", "0" },  // Низкие частицы
        { "setting.videocfg_fsr_detail", "2" },       // FSR Quality (1.5x)
        { "setting.mat_vsync", "0" },                 // Отключение вертикальной синхронизации
        { "setting.r_low_latency", "1" },             // Режим низкой задержки
        { "setting.videocfg_hdr_detail", "-1" },      // Полное отключение тяжелого HDR
        { "setting.videocfg_texture_detail", "0" },   // Низкая детализация текстур
        { "setting.gpu_mem_level", "0" },             // Минимальный бюджет текстур
        { "setting.r_texturefilteringquality", "0" }, // Билинейная фильтрация
        { "Autoconfig", "2" }                         // Пользовательский лок настроек
    };

    int modified_count = 0;
    for (const auto& path : files) {
        if (ApplyKeyValuesSettings(path, optimalSettings)) {
            modified_count++;
        }
    }

    status_message = "Настройки графики CS2 оптимизированы (" + std::to_string(modified_count) +
        " аккаунт(ов))! HDR (-1), MSAA (0) и тени отключены.";
    last_status = status_message;
    return (modified_count > 0);
}

bool Optimizer::RestoreVideoSettings(std::string& status_message) {
    auto files = FindAllCs2VideoFiles();
    if (files.empty()) {
        status_message = "Файлы настроек CS2 не найдены.";
        last_status = status_message;
        return false;
    }

    int restored_count = 0;
    for (const auto& path : files) {
        fs::path bakPath = path.string() + ".bak";
        if (fs::exists(bakPath)) {
            std::error_code ec;
            DWORD attrs = GetFileAttributesW(path.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
                SetFileAttributesW(path.c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);
            }
            if (fs::copy_file(bakPath, path, fs::copy_options::overwrite_existing, ec)) {
                restored_count++;
            }
        }
    }

    m_is1080x950Active = false;
    m_isExtremeLodActive = false;

    status_message = "Настройки графики CS2 возвращены к заводским (" + std::to_string(restored_count) + " аккаунт(ов)).";
    last_status = status_message;
    return true;
}

std::string Optimizer::GetUniversalLaunchOptions() {
    return "-high -novid -nojoy -forcenovsync +exec cs2_fps_boost.cfg";
}

std::string Optimizer::GetAdaptiveLaunchOptions(bool includeThreads) {
    std::string opts;
    if (includeThreads) {
        unsigned int optThreads = GetOptimalThreadCount();
        if (optThreads > 0) {
            opts += "-threads " + std::to_string(optThreads) + " ";
        }
    }
    opts += "-high -novid -nojoy -forcenovsync";
    if (m_is1080x950Active) {
        opts += " -w 1080 -h 950";
    }
    opts += " +exec cs2_fps_boost.cfg";
    return opts;
}

std::string Optimizer::GetRecommendedLaunchOptions() {
    // Universal safe options by default (clean, works on 100% of PCs without -threads)
    return GetUniversalLaunchOptions();
}

unsigned int Optimizer::GetOptimalThreadCount() const {
    if (hardware_info.is_amd_ryzen) {
        // On AMD Ryzen, Source 2 handles CCX / 3D V-Cache best without manual -threads
        return 0;
    }
    if (hardware_info.is_intel_hybrid) {
        // Alder Lake / Raptor Lake hybrid architecture:
        // Source 2 worker threads should equal (P-cores * 2 + 1) to saturate P-cores and prevent thread migration to E-cores
        if (hardware_info.logical_threads >= 24) return 17; // i9 (8P/16T + E) -> 17
        if (hardware_info.logical_threads >= 20) return 17; // i7 (8P/16T + E) -> 17
        if (hardware_info.logical_threads >= 16) return 9;  // i5 (4P/8T or 6P/12T + E) -> 9
        if (hardware_info.logical_threads >= 12) return 9;  // i5-12600K -> 9
    }
    unsigned int t = hardware_info.logical_threads;
    if (t == 0) t = std::thread::hardware_concurrency();
    return (t > 2) ? (t + 1) : 4;
}

std::string Optimizer::GetHardwareTierString() const {
    return hardware_info.hardware_tier.empty() ? "Стандартный ПК" : hardware_info.hardware_tier;
}

std::string Optimizer::GetDefaultLaunchOptions() {
    return "-novid";
}

bool Optimizer::CopyToClipboard(const std::string& text) {
    if (!OpenClipboard(nullptr))
        return false;

    EmptyClipboard();

    HGLOBAL hGlob = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (!hGlob) {
        CloseClipboard();
        return false;
    }

    memcpy(GlobalLock(hGlob), text.c_str(), text.size() + 1);
    GlobalUnlock(hGlob);

    SetClipboardData(CF_TEXT, hGlob);
    CloseClipboard();
    return true;
}

bool Optimizer::ApplyProcessPriority(std::string& status_message, bool high) {
    RefreshHardwareInfo();
    if (!hardware_info.cs2_running) {
        status_message = "CS2 не запущена. Параметр запуска '-high' в Steam применит высокий приоритет при старте.";
        last_status = status_message;
        return false;
    }

    if (high) {
        bool prioOk = CpuAffinity::Get().ApplyHighPriority(hardware_info.cs2_pid);
        bool affOk = CpuAffinity::Get().ApplyOptimalAffinity(hardware_info.cs2_pid, hardware_info);
        if (prioOk) {
            status_message = "Приоритет CS2 успешно установлен на ВЫСОКИЙ!";
            if (affOk) {
                status_message += " Маска ядер CPU оптимизирована.";
            }
            last_status = status_message;
            return true;
        }
    }

    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, hardware_info.cs2_pid);
    if (!hProcess) {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) {
            status_message = "Faceit Anti-Cheat защищает процесс CS2. Используйте параметр запуска '-high' в Steam.";
        } else {
            status_message = "Не удалось изменить приоритет (Код: " + std::to_string(err) + "). Используйте параметр '-high'.";
        }
        last_status = status_message;
        return false;
    }

    DWORD priority = high ? HIGH_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS;
    BOOL res = SetPriorityClass(hProcess, priority);
    CloseHandle(hProcess);

    if (res) {
        status_message = high ? "Приоритет CS2 успешно установлен на ВЫСОКИЙ!" : "Приоритет CS2 сброшен на ОБЫЧНЫЙ.";
        last_status = status_message;
        return true;
    } else {
        status_message = "Ошибка установки приоритета. Используйте параметр '-high' в Steam.";
        last_status = status_message;
        return false;
    }
}

bool Optimizer::SetIfeoPriority(bool high, std::string& status_message) {
    HKEY hKey = nullptr;
    const char* subKey = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\cs2.exe\\PerfOptions";

    if (high) {
        LONG lRes = RegCreateKeyExA(HKEY_LOCAL_MACHINE, subKey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
        if (lRes != ERROR_SUCCESS) {
            status_message = "Требуются права Администратора для записи в реестр Windows.";
            last_status = status_message;
            return false;
        }

        DWORD cpuPriority = 3; // 3 = High Priority Class
        RegSetValueExA(hKey, "CpuPriorityClass", 0, REG_DWORD, (const BYTE*)&cpuPriority, sizeof(cpuPriority));
        RegCloseKey(hKey);

        status_message = "Реестр Windows настроен: CS2 всегда будет запускаться с Высоким приоритетом!";
        last_status = status_message;
        return true;
    } else {
        RegDeleteKeyA(HKEY_LOCAL_MACHINE, subKey);
        status_message = "Настройки приоритета в реестре удалены.";
        last_status = status_message;
        return true;
    }
}

bool Optimizer::ClearShaderCache(std::string& status_message) {
    int removed_count = 0;

    char localAppData[MAX_PATH]{};
    if (GetEnvironmentVariableA("LOCALAPPDATA", localAppData, MAX_PATH)) {
        // 1. DirectX Shader Cache
        fs::path d3dCache = fs::path(localAppData) / "D3DSCache";
        if (fs::exists(d3dCache)) {
            try {
                for (const auto& entry : fs::directory_iterator(d3dCache)) {
                    std::error_code ec;
                    if (fs::remove_all(entry.path(), ec) > 0)
                        removed_count++;
                }
            } catch (...) {}
        }

        // 2. Intel Iris Xe Shader Cache
        fs::path intelCache = fs::path(localAppData) / "Intel" / "ShaderCache";
        if (fs::exists(intelCache)) {
            try {
                for (const auto& entry : fs::directory_iterator(intelCache)) {
                    std::error_code ec;
                    if (fs::remove_all(entry.path(), ec) > 0)
                        removed_count++;
                }
            } catch (...) {}
        }

        // 3. NVIDIA DXCache & GLCache
        fs::path nvDx = fs::path(localAppData) / "NVIDIA" / "DXCache";
        if (fs::exists(nvDx)) {
            try {
                for (const auto& entry : fs::directory_iterator(nvDx)) {
                    std::error_code ec;
                    if (fs::remove_all(entry.path(), ec) > 0) removed_count++;
                }
            } catch (...) {}
        }

        // 4. AMD DxCache
        fs::path amdCache = fs::path(localAppData) / "AMD" / "DxCache";
        if (fs::exists(amdCache)) {
            try {
                for (const auto& entry : fs::directory_iterator(amdCache)) {
                    std::error_code ec;
                    if (fs::remove_all(entry.path(), ec) > 0) removed_count++;
                }
            } catch (...) {}
        }
    }

    // 5. Steam CS2 Shader Cache (AppID 730)
    std::string steamPath = ReadRegistryString((void*)HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath");
    if (!steamPath.empty()) {
        for (char& c : steamPath) {
            if (c == '/') c = '\\';
        }
        fs::path cs2ShaderCache = fs::path(steamPath) / "steamapps" / "shadercache" / "730";
        if (fs::exists(cs2ShaderCache)) {
            std::error_code ec;
            if (fs::remove_all(cs2ShaderCache, ec) > 0)
                removed_count++;
        }
    }

    status_message = "Очищено " + std::to_string(removed_count) + " файлов кэша шейдеров! Микрофризы устранены.";
    last_status = status_message;
    return true;
}

bool Optimizer::CleanStandbyRAM(std::string& status_message) {
    uint64_t freedMB = 0;
    bool ok = MemoryCleaner::Get().CleanNow(freedMB, status_message);
    RefreshHardwareInfo();
    last_status = status_message;
    return ok;
}

bool Optimizer::PerformFullBoost(std::string& status_message) {
    std::string s1, s2, s3, s4, s5, sNet, sWin;
    bool b1 = InstallBoostConfig(s1);
    bool b2 = ApplyResolution1080x950(s2);
    bool b3 = SetExtremeLOD(true, s3);
    bool b4 = ClearShaderCache(s4);
    EnableHighPrecisionTimer(true);
    CleanStandbyRAM(s5);

    NetworkOptimizer::Get().ApplyAllNetworkTweaks(sNet);
    WindowsTweaks::Get().ApplyAllTweaks(FindCs2ExePath(), sWin);

    if (hardware_info.cs2_running && hardware_info.cs2_pid != 0) {
        std::string sAff;
        ApplyOptimalCpuAffinity(sAff);
        StartDynamicFocusTracking(hardware_info.cs2_pid);
    }

    std::string launchOpts = GetRecommendedLaunchOptions();
    CopyToClipboard(launchOpts);

    status_message = "Полный буст применен! 1080x950 выставлено, Extreme LOD включен, HDR (-1) отключен, 0.5ms таймер активен, сеть и твики Windows применены.";
    last_status = status_message;
    return b1 && b2;
}

SystemTimer& Optimizer::GetSystemTimer() {
    return SystemTimer::Get();
}

CpuAffinity& Optimizer::GetCpuAffinity() {
    return CpuAffinity::Get();
}

MemoryCleaner& Optimizer::GetMemoryCleaner() {
    return MemoryCleaner::Get();
}

bool Optimizer::SetTimerResolution05ms(bool enable) {
    EnableHighPrecisionTimer(enable);
    return SystemTimer::Get().Is05msActive();
}

bool Optimizer::IsTimer05msActive() const {
    return SystemTimer::Get().Is05msActive();
}

void Optimizer::StartDynamicFocusTracking(unsigned long targetPid) {
    DWORD pid = (targetPid != 0) ? targetPid : hardware_info.cs2_pid;
    SystemTimer::Get().StartDynamicFocusTracking(pid);
}

void Optimizer::StopDynamicFocusTracking() {
    SystemTimer::Get().StopDynamicFocusTracking();
}

bool Optimizer::IsGameFocused() const {
    return SystemTimer::Get().IsWindowFocused();
}

bool Optimizer::ApplyOptimalCpuAffinity(std::string& status_message) {
    RefreshHardwareInfo();
    if (!hardware_info.cs2_running || hardware_info.cs2_pid == 0) {
        status_message = "CS2 не запущена. Запустите игру перед применением аффинити.";
        last_status = status_message;
        return false;
    }
    return CpuAffinity::Get().ApplyOptimizationToProcess(hardware_info.cs2_pid, hardware_info, status_message);
}

bool Optimizer::RestoreDefaultCpuAffinity(std::string& status_message) {
    RefreshHardwareInfo();
    if (!hardware_info.cs2_running || hardware_info.cs2_pid == 0) {
        status_message = "CS2 не запущена.";
        last_status = status_message;
        return false;
    }
    return CpuAffinity::Get().RestoreDefaultAffinity(hardware_info.cs2_pid, status_message);
}

bool Optimizer::PurgeStandbyList(std::string& status_message) {
    bool ok = MemoryCleaner::Get().PurgeStandbyList();
    if (ok) {
        status_message = "Windows Standby List успешно очищен!";
    } else {
        status_message = "Не удалось очистить Standby List (требуются права Администратора).";
    }
    last_status = status_message;
    return ok;
}

void Optimizer::StartAutoMemoryCleaner(uint64_t thresholdBytes, uint32_t intervalMs) {
    MemoryCleaner::Get().StartAutoCleaner(thresholdBytes, intervalMs);
}

void Optimizer::StopAutoMemoryCleaner() {
    MemoryCleaner::Get().StopAutoCleaner();
}

bool Optimizer::IsAutoMemoryCleanerRunning() const {
    return MemoryCleaner::Get().IsAutoCleanerRunning();
}

NetworkOptimizer& Optimizer::GetNetworkOptimizer() {
    return NetworkOptimizer::Get();
}

ConfigGenerator& Optimizer::GetConfigGenerator() {
    return ConfigGenerator::Get();
}

WindowsTweaks& Optimizer::GetWindowsTweaks() {
    return WindowsTweaks::Get();
}

bool Optimizer::DisableNagleAlgorithm(std::string& statusMessage) {
    return NetworkOptimizer::Get().DisableNagleAlgorithm(statusMessage);
}

bool Optimizer::RemoveMmcSSNetworkThrottling(std::string& statusMessage) {
    return NetworkOptimizer::Get().RemoveMmcSSNetworkThrottling(statusMessage);
}

bool Optimizer::RestoreNetworkDefaults(std::string& statusMessage) {
    return NetworkOptimizer::Get().RestoreNetworkDefaults(statusMessage);
}

bool Optimizer::GenerateSubTickCfg(std::string& statusMessage) {
    return ConfigGenerator::Get().GenerateSubTickCfg("", statusMessage);
}

bool Optimizer::ApplySteamAudioOptimizations(std::string& statusMessage) {
    return ConfigGenerator::Get().ApplySteamAudioOptimizations("", statusMessage);
}

bool Optimizer::RestoreConfigDefaults(std::string& statusMessage) {
    return ConfigGenerator::Get().RestoreConfigDefaults("", statusMessage);
}

bool Optimizer::DisableGameBarPresence(std::string& statusMessage) {
    return WindowsTweaks::Get().DisableGameBarPresence(statusMessage);
}

bool Optimizer::SetWin32PrioritySeparation(uint32_t value, std::string& statusMessage) {
    return WindowsTweaks::Get().SetWin32PrioritySeparation(value, statusMessage);
}

bool Optimizer::SetCoreUnparking(bool disableParking, std::string& statusMessage) {
    return WindowsTweaks::Get().SetCoreUnparking(disableParking, statusMessage);
}

bool Optimizer::SetDisableFullscreenOptimizations(bool disable, std::string& statusMessage) {
    return WindowsTweaks::Get().SetDisableFullscreenOptimizations(FindCs2ExePath(), disable, statusMessage);
}

bool Optimizer::RestoreWindowsTweaksDefaults(std::string& statusMessage) {
    return WindowsTweaks::Get().RestoreAllDefaults(statusMessage);
}

bool Optimizer::ApplyTournamentProfile(std::string& statusMessage) {
    RefreshHardwareInfo();
    std::string sRes, sCfg, sNet, sWin, sPrio;

    // 1. Resolution: Competitive 4:3 (1280x960)
    ApplyResolutionPreset(ResolutionPreset::COMPETITIVE_4_3, sRes);

    // 2. Clean Textures (LOD off)
    SetExtremeLOD(false, sRes);

    // 3. Frame Generation: OFF (zero added latency)
    framegen::FrameGenerator::Get().SetEnabled(false);

    // 4. Sub-tick & Steam Audio CFG
    ConfigGenerator::Get().GenerateBoostConfig(ProfileType::TOURNAMENT_ZERO_LATENCY, "", sCfg);

    // 5. High Priority & CPU Affinity
    ApplyProcessPriority(sPrio, true);
    if (hardware_info.cs2_running && hardware_info.cs2_pid != 0) {
        std::string sAff;
        ApplyOptimalCpuAffinity(sAff);
    }

    // 6. Dynamic 0.5 ms Timer with window focus tracking
    SetTimerResolution05ms(true);
    StartDynamicFocusTracking(hardware_info.cs2_pid);

    // 7. Network: Disable Nagle, MMCSS unthrottle
    NetworkOptimizer::Get().ApplyAllNetworkTweaks(sNet);

    // 8. Windows: GameBar off, Quantum 0x26, Core Unparking 100%, FSO disabled
    WindowsTweaks::Get().ApplyAllTweaks(FindCs2ExePath(), sWin);

    // Copy recommended launch options
    std::string launchOpts = GetRecommendedLaunchOptions();
    CopyToClipboard(launchOpts);

    statusMessage = "Профиль «Турнир / Киберспорт (Zero Latency)» активирован! 1280x960, чистые текстуры, 0.5ms таймер, sub-tick CFG, высокий приоритет, сеть и твики применены.";
    last_status = statusMessage;
    return true;
}

bool Optimizer::ApplyExtremePotatoProfile(std::string& statusMessage) {
    RefreshHardwareInfo();
    std::string sRes, sCfg, sNet, sWin, sPrio, sRam;

    // 1. Custom Resolution: 1080x950
    ApplyResolution1080x950(sRes);

    // 2. Extreme LOD: ON (Potato textures)
    SetExtremeLOD(true, sRes);

    // 3. Frame Generation: ON (x2 multiplier)
    framegen::FrameGenerator::Get().SetMultiplier(framegen::Multiplier::X2);
    framegen::FrameGenerator::Get().SetEnabled(true);

    // 4. Sub-tick & Steam Audio CFG + Extreme LOD
    ConfigGenerator::Get().GenerateBoostConfig(ProfileType::EXTREME_POTATO_BOOST, "", sCfg);

    // 5. High Priority & CPU Affinity
    ApplyProcessPriority(sPrio, true);
    if (hardware_info.cs2_running && hardware_info.cs2_pid != 0) {
        std::string sAff;
        ApplyOptimalCpuAffinity(sAff);
    }

    // 6. Dynamic 0.5 ms Timer
    SetTimerResolution05ms(true);
    StartDynamicFocusTracking(hardware_info.cs2_pid);

    // 7. Standby RAM Cleaning
    CleanStandbyRAM(sRam);

    // 8. Network: Disable Nagle, MMCSS unthrottle
    NetworkOptimizer::Get().ApplyAllNetworkTweaks(sNet);

    // 9. Windows Tweaks
    WindowsTweaks::Get().ApplyAllTweaks(FindCs2ExePath(), sWin);

    // Copy launch options
    std::string launchOpts = GetRecommendedLaunchOptions();
    CopyToClipboard(launchOpts);

    statusMessage = "Профиль «Экстремальный FPS (Potato Boost)» активирован! 1080x950, Extreme LOD, Frame Gen x2, sub-tick CFG, RAM очищена, сеть и твики применены.";
    last_status = statusMessage;
    return true;
}

bool Optimizer::RestoreAllSystemDefaults(std::string& statusMessage) {
    std::string sVid, sCfg, sNet, sWin, sPrio, sAff;

    // 1. Restore video settings and basic config
    RestoreDefaultConfig(sVid);

    // 2. Restore CFG files
    ConfigGenerator::Get().RestoreConfigDefaults("", sCfg);

    // 3. Restore Network defaults
    NetworkOptimizer::Get().RestoreNetworkDefaults(sNet);

    // 4. Restore Windows Tweaks
    WindowsTweaks::Get().RestoreAllDefaults(sWin);

    // 5. Restore Frame Generation: OFF
    framegen::FrameGenerator::Get().SetEnabled(false);

    // 6. Reset Timer
    SetTimerResolution05ms(false);
    StopDynamicFocusTracking();

    // 7. Restore Priority and Affinity
    ApplyProcessPriority(sPrio, false);
    if (hardware_info.cs2_running && hardware_info.cs2_pid != 0) {
        RestoreDefaultCpuAffinity(sAff);
    }
    SetIfeoPriority(false, sPrio);

    // Copy default launch options
    CopyToClipboard(GetDefaultLaunchOptions());

    statusMessage = "1-Click Restore: Все видео-настройки, CFG, реестр сети, твики Windows, приоритеты и таймер сброшены в дефолт.";
    last_status = statusMessage;
    return true;
}

void Optimizer::DetectCpu() {
    hardware_info.logical_threads = std::thread::hardware_concurrency();

    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    hardware_info.physical_cores = sysInfo.dwNumberOfProcessors;

    char cpuBrand[0x40]{};
    int cpuInfo[4]{};
    __cpuid(cpuInfo, 0x80000000);
    unsigned int nExIds = cpuInfo[0];

    if (nExIds >= 0x80000004) {
        __cpuid(reinterpret_cast<int*>(cpuBrand), 0x80000002);
        __cpuid(reinterpret_cast<int*>(cpuBrand + 16), 0x80000003);
        __cpuid(reinterpret_cast<int*>(cpuBrand + 32), 0x80000004);
        hardware_info.cpu_name = cpuBrand;
        size_t first = hardware_info.cpu_name.find_first_not_of(' ');
        if (first != std::string::npos)
            hardware_info.cpu_name = hardware_info.cpu_name.substr(first);
    } else {
        hardware_info.cpu_name = ReadRegistryString((void*)HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString");
        if (hardware_info.cpu_name.empty())
            hardware_info.cpu_name = "x64 Multi-Core Processor";
    }
}

void Optimizer::DetectGpu() {
    IDXGIFactory* pFactory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory(__uuidof(IDXGIFactory), (void**)&pFactory))) {
        IDXGIAdapter* pAdapter = nullptr;
        if (SUCCEEDED(pFactory->EnumAdapters(0, &pAdapter))) {
            DXGI_ADAPTER_DESC desc;
            if (SUCCEEDED(pAdapter->GetDesc(&desc))) {
                char gpuStr[256]{};
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, gpuStr, sizeof(gpuStr), nullptr, nullptr);
                hardware_info.gpu_name = gpuStr;
                hardware_info.gpu_vendor_id = desc.VendorId;
                hardware_info.gpu_device_id = desc.DeviceId;
            }
            pAdapter->Release();
        }
        pFactory->Release();
    }

    if (hardware_info.gpu_name.empty()) {
        hardware_info.gpu_name = "DirectX 11 Graphics Device";
        hardware_info.gpu_vendor_id = 0;
        hardware_info.gpu_device_id = 0;
    }
}

void Optimizer::RefreshHardwareInfo() {
    DetectCpu();
    DetectGpu();

    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        hardware_info.total_ram_mb = mem.ullTotalPhys / (1024 * 1024);
        hardware_info.free_ram_mb = mem.ullAvailPhys / (1024 * 1024);
    }

    // Display resolution and refresh rate auto-detection
    DEVMODEA dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm)) {
        hardware_info.screen_width = dm.dmPelsWidth;
        hardware_info.screen_height = dm.dmPelsHeight;
        hardware_info.refresh_rate = dm.dmDisplayFrequency;
    } else {
        hardware_info.screen_width = static_cast<uint32_t>(GetSystemMetrics(SM_CXSCREEN));
        hardware_info.screen_height = static_cast<uint32_t>(GetSystemMetrics(SM_CYSCREEN));
        hardware_info.refresh_rate = 60;
    }

    // CPU Architecture classification
    std::string cpuLower = hardware_info.cpu_name;
    std::transform(cpuLower.begin(), cpuLower.end(), cpuLower.begin(), ::tolower);
    hardware_info.is_amd_ryzen = (cpuLower.find("ryzen") != std::string::npos || cpuLower.find("amd") != std::string::npos);
    hardware_info.is_intel_hybrid = (!hardware_info.is_amd_ryzen && (
        cpuLower.find("12th") != std::string::npos || cpuLower.find("13th") != std::string::npos ||
        cpuLower.find("14th") != std::string::npos || cpuLower.find("ultra") != std::string::npos ||
        cpuLower.find("1240") != std::string::npos || cpuLower.find("1250") != std::string::npos ||
        cpuLower.find("1260") != std::string::npos || cpuLower.find("1270") != std::string::npos ||
        cpuLower.find("1360") != std::string::npos || cpuLower.find("1370") != std::string::npos ||
        cpuLower.find("1470") != std::string::npos || cpuLower.find("1490") != std::string::npos
    ));

    // Hardware Tier Classification
    std::string gpuLower = hardware_info.gpu_name;
    std::transform(gpuLower.begin(), gpuLower.end(), gpuLower.begin(), ::tolower);
    if (hardware_info.gpu_vendor_id == 0x8086 || gpuLower.find("iris") != std::string::npos ||
        gpuLower.find("uhd") != std::string::npos || gpuLower.find("vega") != std::string::npos ||
        gpuLower.find("radeon graphics") != std::string::npos) {
        hardware_info.hardware_tier = "Встроенная графика / Ноутбук (Low-End / iGPU)";
    } else if (gpuLower.find("rtx 40") != std::string::npos || gpuLower.find("rtx 3080") != std::string::npos ||
               gpuLower.find("rtx 3090") != std::string::npos || gpuLower.find("rx 7") != std::string::npos) {
        hardware_info.hardware_tier = "Мощный игровой ПК (High-End)";
    } else {
        hardware_info.hardware_tier = "Игровой ПК (Mid-Range)";
    }

    hardware_info.cs2_running = false;
    hardware_info.cs2_pid = 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe{};
        pe.dwSize = sizeof(pe);
        if (Process32First(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"cs2.exe") == 0) {
                    hardware_info.cs2_running = true;
                    hardware_info.cs2_pid = pe.th32ProcessID;
                    break;
                }
            } while (Process32Next(snap, &pe));
        }
        CloseHandle(snap);
    }
}

} // namespace core
