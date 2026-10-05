#pragma once

#include <windows.h>
#include <string>
#include <vector>

namespace core {

class NetworkOptimizer {
public:
    static NetworkOptimizer& Get();

    // R5: Disable Nagle Algorithm across all active network interfaces
    // Sets TcpAckFrequency = 1, TCPNoDelay = 1, TcpDelAckTicks = 0 in HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces\{GUID}
    bool DisableNagleAlgorithm(std::string& status);

    // R5: Remove MMCSS Network Throttling & prioritize gaming tasks
    // Sets NetworkThrottlingIndex = 0xFFFFFFFF, SystemResponsiveness = 0 in HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Multimedia\SystemProfile
    // Sets GPU Priority = 8, Priority = 6, Scheduling Category = "High", SFIO Priority = "High" in Tasks\Games
    bool RemoveMmcSSNetworkThrottling(std::string& status);

    // R5: Revert network registry settings to Windows defaults
    bool RestoreNetworkDefaults(std::string& status);

    // Apply both Nagle disable and MMCSS unthrottling
    bool ApplyAllNetworkTweaks(std::string& status);

    // State inspection
    bool IsNagleDisabled() const;
    bool IsMmcSSThrottlingRemoved() const;
    int GetModifiedInterfaceCount() const { return m_modifiedInterfaces; }

private:
    NetworkOptimizer();
    ~NetworkOptimizer() = default;

    NetworkOptimizer(const NetworkOptimizer&) = delete;
    NetworkOptimizer& operator=(const NetworkOptimizer&) = delete;

    std::vector<std::wstring> EnumerateNetworkInterfaces();
    bool SetRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD value);
    bool SetRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, const std::wstring& value);
    bool DeleteRegistryValue(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName);
    DWORD QueryRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD defaultValue) const;

    int m_modifiedInterfaces = 0;
};

} // namespace core

using NetworkOptimizer = core::NetworkOptimizer;
