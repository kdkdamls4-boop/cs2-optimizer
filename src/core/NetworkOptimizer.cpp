#include "NetworkOptimizer.hpp"

#include <iostream>
#include <sstream>

namespace core {

NetworkOptimizer& NetworkOptimizer::Get() {
    static NetworkOptimizer instance;
    return instance;
}

NetworkOptimizer::NetworkOptimizer()
    : m_modifiedInterfaces(0) {
}

std::vector<std::wstring> NetworkOptimizer::EnumerateNetworkInterfaces() {
    std::vector<std::wstring> interfaces;
    const std::wstring interfacesKey = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces";

    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(HKEY_LOCAL_MACHINE, interfacesKey.c_str(), 0, KEY_READ, &hKey);
    if (status != ERROR_SUCCESS) {
        return interfaces;
    }

    DWORD subkeyCount = 0;
    DWORD maxSubkeyLen = 0;
    status = RegQueryInfoKeyW(hKey, nullptr, nullptr, nullptr, &subkeyCount, &maxSubkeyLen, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    if (status == ERROR_SUCCESS && subkeyCount > 0) {
        std::vector<wchar_t> nameBuf(maxSubkeyLen + 1);
        for (DWORD i = 0; i < subkeyCount; ++i) {
            DWORD nameLen = static_cast<DWORD>(nameBuf.size());
            if (RegEnumKeyExW(hKey, i, nameBuf.data(), &nameLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                interfaces.emplace_back(nameBuf.data(), nameLen);
            }
        }
    }

    RegCloseKey(hKey);
    return interfaces;
}

bool NetworkOptimizer::SetRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD value) {
    HKEY hKey = nullptr;
    LSTATUS status = RegCreateKeyExW(
        hKeyRoot,
        subKey.c_str(),
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE | KEY_QUERY_VALUE,
        nullptr,
        &hKey,
        nullptr
    );

    if (status != ERROR_SUCCESS) {
        return false;
    }

    status = RegSetValueExW(
        hKey,
        valueName.c_str(),
        0,
        REG_DWORD,
        reinterpret_cast<const BYTE*>(&value),
        sizeof(DWORD)
    );

    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS);
}

bool NetworkOptimizer::SetRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, const std::wstring& value) {
    HKEY hKey = nullptr;
    LSTATUS status = RegCreateKeyExW(
        hKeyRoot,
        subKey.c_str(),
        0,
        nullptr,
        REG_OPTION_NON_VOLATILE,
        KEY_SET_VALUE | KEY_QUERY_VALUE,
        nullptr,
        &hKey,
        nullptr
    );

    if (status != ERROR_SUCCESS) {
        return false;
    }

    DWORD byteSize = static_cast<DWORD>((value.length() + 1) * sizeof(wchar_t));
    status = RegSetValueExW(
        hKey,
        valueName.c_str(),
        0,
        REG_SZ,
        reinterpret_cast<const BYTE*>(value.c_str()),
        byteSize
    );

    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS);
}

bool NetworkOptimizer::DeleteRegistryValue(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName) {
    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(hKeyRoot, subKey.c_str(), 0, KEY_SET_VALUE, &hKey);
    if (status != ERROR_SUCCESS) {
        return false;
    }

    status = RegDeleteValueW(hKey, valueName.c_str());
    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND);
}

DWORD NetworkOptimizer::QueryRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD defaultValue) const {
    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(hKeyRoot, subKey.c_str(), 0, KEY_QUERY_VALUE, &hKey);
    if (status != ERROR_SUCCESS) {
        return defaultValue;
    }

    DWORD type = 0;
    DWORD data = 0;
    DWORD dataSize = sizeof(data);
    status = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(&data), &dataSize);
    RegCloseKey(hKey);

    if (status == ERROR_SUCCESS && type == REG_DWORD) {
        return data;
    }
    return defaultValue;
}

bool NetworkOptimizer::DisableNagleAlgorithm(std::string& status) {
    auto interfaces = EnumerateNetworkInterfaces();
    if (interfaces.empty()) {
        status = "Сетевые интерфейсы не найдены в реестре.";
        return false;
    }

    int successCount = 0;
    int accessDeniedCount = 0;
    const std::wstring baseKey = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";

    for (const auto& guid : interfaces) {
        std::wstring targetKey = baseKey + guid;

        bool b1 = SetRegistryDword(HKEY_LOCAL_MACHINE, targetKey, L"TcpAckFrequency", 1);
        bool b2 = SetRegistryDword(HKEY_LOCAL_MACHINE, targetKey, L"TCPNoDelay", 1);
        bool b3 = SetRegistryDword(HKEY_LOCAL_MACHINE, targetKey, L"TcpDelAckTicks", 0);

        if (b1 && b2 && b3) {
            successCount++;
        } else {
            // Check if failure was access denied
            HKEY testKey = nullptr;
            LSTATUS s = RegOpenKeyExW(HKEY_LOCAL_MACHINE, targetKey.c_str(), 0, KEY_SET_VALUE, &testKey);
            if (s == ERROR_ACCESS_DENIED) {
                accessDeniedCount++;
            } else if (testKey) {
                RegCloseKey(testKey);
            }
        }
    }

    m_modifiedInterfaces = successCount;

    if (accessDeniedCount > 0 && successCount == 0) {
        status = "Отказано в доступе (требуются права Администратора для HKLM).";
        return false;
    }

    if (successCount > 0) {
        status = "Алгоритм Нейгла отключен на " + std::to_string(successCount) +
                 " интерфейс(ах): TcpAckFrequency=1, TCPNoDelay=1, TcpDelAckTicks=0.";
        return true;
    }

    status = "Не удалось применить параметры Нейгла на сетевых адаптерах.";
    return false;
}

bool NetworkOptimizer::RemoveMmcSSNetworkThrottling(std::string& status) {
    const std::wstring sysProfileKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
    const std::wstring gamesKey = sysProfileKey + L"\\Tasks\\Games";

    bool b1 = SetRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"NetworkThrottlingIndex", 0xFFFFFFFF);
    bool b2 = SetRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"SystemResponsiveness", 0);

    bool b3 = SetRegistryDword(HKEY_LOCAL_MACHINE, gamesKey, L"GPU Priority", 8);
    bool b4 = SetRegistryDword(HKEY_LOCAL_MACHINE, gamesKey, L"Priority", 6);
    bool b5 = SetRegistryString(HKEY_LOCAL_MACHINE, gamesKey, L"Scheduling Category", L"High");
    bool b6 = SetRegistryString(HKEY_LOCAL_MACHINE, gamesKey, L"SFIO Priority", L"High");

    if (b1 && b2 && b3 && b4 && b5 && b6) {
        status = "Сетевой троттлинг MMCSS удален (NetworkThrottlingIndex=0xFFFFFFFF, SystemResponsiveness=0, Games Priority=High).";
        return true;
    }

    if (!b1 || !b2) {
        HKEY testKey = nullptr;
        LSTATUS s = RegOpenKeyExW(HKEY_LOCAL_MACHINE, sysProfileKey.c_str(), 0, KEY_SET_VALUE, &testKey);
        if (s == ERROR_ACCESS_DENIED) {
            status = "Отказано в доступе (требуются права Администратора для Multimedia SystemProfile).";
            return false;
        }
        if (testKey) RegCloseKey(testKey);
    }

    status = "Частичное применение MMCSS твиков (проверьте права Администратора).";
    return false;
}

bool NetworkOptimizer::RestoreNetworkDefaults(std::string& status) {
    // 1. Revert Nagle on all interfaces
    auto interfaces = EnumerateNetworkInterfaces();
    int revertedInterfaces = 0;
    const std::wstring baseKey = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\";

    for (const auto& guid : interfaces) {
        std::wstring targetKey = baseKey + guid;
        bool d1 = DeleteRegistryValue(HKEY_LOCAL_MACHINE, targetKey, L"TcpAckFrequency");
        bool d2 = DeleteRegistryValue(HKEY_LOCAL_MACHINE, targetKey, L"TCPNoDelay");
        bool d3 = DeleteRegistryValue(HKEY_LOCAL_MACHINE, targetKey, L"TcpDelAckTicks");
        if (d1 || d2 || d3) {
            revertedInterfaces++;
        }
    }

    // 2. Revert MMCSS SystemProfile
    const std::wstring sysProfileKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
    const std::wstring gamesKey = sysProfileKey + L"\\Tasks\\Games";

    // Windows standard defaults: NetworkThrottlingIndex = 10 (0xA), SystemResponsiveness = 20 (0x14)
    bool b1 = SetRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"NetworkThrottlingIndex", 10);
    bool b2 = SetRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"SystemResponsiveness", 20);

    // Revert Games task
    bool b3 = SetRegistryDword(HKEY_LOCAL_MACHINE, gamesKey, L"GPU Priority", 8);
    bool b4 = SetRegistryDword(HKEY_LOCAL_MACHINE, gamesKey, L"Priority", 2);
    bool b5 = SetRegistryString(HKEY_LOCAL_MACHINE, gamesKey, L"Scheduling Category", L"Medium");
    bool b6 = SetRegistryString(HKEY_LOCAL_MACHINE, gamesKey, L"SFIO Priority", L"Normal");

    m_modifiedInterfaces = 0;
    status = "Сетевые параметры Windows (Нейгл, MMCSS, Tasks\\Games) возвращены к системным дефолтам.";
    return true;
}

bool NetworkOptimizer::ApplyAllNetworkTweaks(std::string& status) {
    std::string s1, s2;
    bool b1 = DisableNagleAlgorithm(s1);
    bool b2 = RemoveMmcSSNetworkThrottling(s2);

    if (b1 && b2) {
        status = "Сетевой стек оптимизирован для Sub-Tick: Нейгл выключен, MMCSS троттлинг снят.";
        return true;
    } else if (b1) {
        status = s1 + " (MMCSS: " + s2 + ")";
        return true;
    } else if (b2) {
        status = s2 + " (Нейгл: " + s1 + ")";
        return true;
    }

    status = "Ошибка применения сетевых твиков: " + s1 + " | " + s2;
    return false;
}

bool NetworkOptimizer::IsNagleDisabled() const {
    const std::wstring interfacesKey = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces";
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, interfacesKey.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }

    DWORD subkeyCount = 0;
    DWORD maxSubkeyLen = 0;
    if (RegQueryInfoKeyW(hKey, nullptr, nullptr, nullptr, &subkeyCount, &maxSubkeyLen, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
        std::vector<wchar_t> nameBuf(maxSubkeyLen + 1);
        for (DWORD i = 0; i < subkeyCount; ++i) {
            DWORD nameLen = static_cast<DWORD>(nameBuf.size());
            if (RegEnumKeyExW(hKey, i, nameBuf.data(), &nameLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                std::wstring subKeyPath = interfacesKey + L"\\" + nameBuf.data();
                DWORD noDelay = QueryRegistryDword(HKEY_LOCAL_MACHINE, subKeyPath, L"TCPNoDelay", 0);
                DWORD ackFreq = QueryRegistryDword(HKEY_LOCAL_MACHINE, subKeyPath, L"TcpAckFrequency", 0);
                if (noDelay == 1 && ackFreq == 1) {
                    RegCloseKey(hKey);
                    return true;
                }
            }
        }
    }

    RegCloseKey(hKey);
    return false;
}

bool NetworkOptimizer::IsMmcSSThrottlingRemoved() const {
    const std::wstring sysProfileKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile";
    DWORD throttling = QueryRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"NetworkThrottlingIndex", 10);
    DWORD responsiveness = QueryRegistryDword(HKEY_LOCAL_MACHINE, sysProfileKey, L"SystemResponsiveness", 20);
    return (throttling == 0xFFFFFFFF && responsiveness == 0);
}

} // namespace core
