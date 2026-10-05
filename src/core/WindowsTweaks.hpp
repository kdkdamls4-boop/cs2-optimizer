#pragma once

#include <windows.h>
#include <string>

namespace core {

class WindowsTweaks {
public:
    static WindowsTweaks& Get();

    // R6: Disable GameBarPresenceWriter and GameDVR via registry
    // Sets ActivationType = 0 under ActivatableClassId PresenceWriter, and AppCaptureEnabled = 0 under GameDVR
    bool DisableGameBarPresence(std::string& status);

    // R6: Configure scheduler quantum Win32PrioritySeparation (default 0x26 = 38 dec, 3:1 variable quanta)
    bool SetWin32PrioritySeparation(DWORD value, std::string& status);

    // R6: Unpark CPU cores via powercfg (CPMINCORES 100% on AC and DC)
    bool SetCoreUnparking(bool disableParking, std::string& status);

    // R6: Disable Fullscreen Optimizations (~ DISABLEDXMAXIMIZEDWINDOWEDMODE in AppCompatFlags\Layers)
    bool SetDisableFullscreenOptimizations(const std::string& cs2ExePath, bool disable, std::string& status);

    // R6: 1-Click System Restore: resets quantum to default (0x2), restores GameBar, core parking, and clears AppCompatFlags
    bool RestoreAllDefaults(std::string& status);

    // Apply all Windows tweaks together
    bool ApplyAllTweaks(const std::string& cs2ExePath, std::string& status);

    // Inspection queries
    bool IsGameBarDisabled() const;
    DWORD GetWin32PrioritySeparation() const;
    bool IsFullscreenOptimizationDisabled(const std::string& cs2ExePath = "") const;

private:
    WindowsTweaks() = default;
    ~WindowsTweaks() = default;

    WindowsTweaks(const WindowsTweaks&) = delete;
    WindowsTweaks& operator=(const WindowsTweaks&) = delete;

    bool SetRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD value);
    bool SetRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, const std::wstring& value);
    bool DeleteRegistryValue(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName);
    DWORD QueryRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD defaultValue) const;
    std::wstring QueryRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName) const;

    bool RunSilentCommand(const std::wstring& cmdLine);
    std::string ResolveCs2Exe(const std::string& inputPath) const;
};

} // namespace core

using WindowsTweaks = core::WindowsTweaks;
