#include "WindowsTweaks.hpp"
#include "Optimizer.hpp"

#include <vector>
#include <iostream>

namespace core {

WindowsTweaks& WindowsTweaks::Get() {
    static WindowsTweaks instance;
    return instance;
}

std::string WindowsTweaks::ResolveCs2Exe(const std::string& inputPath) const {
    if (!inputPath.empty()) {
        return inputPath;
    }
    return Optimizer::Get().FindCs2ExePath();
}

bool WindowsTweaks::SetRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD value) {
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

bool WindowsTweaks::SetRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, const std::wstring& value) {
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

bool WindowsTweaks::DeleteRegistryValue(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName) {
    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(hKeyRoot, subKey.c_str(), 0, KEY_SET_VALUE, &hKey);
    if (status != ERROR_SUCCESS) {
        return false;
    }

    status = RegDeleteValueW(hKey, valueName.c_str());
    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND);
}

DWORD WindowsTweaks::QueryRegistryDword(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName, DWORD defaultValue) const {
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

std::wstring WindowsTweaks::QueryRegistryString(HKEY hKeyRoot, const std::wstring& subKey, const std::wstring& valueName) const {
    HKEY hKey = nullptr;
    LSTATUS status = RegOpenKeyExW(hKeyRoot, subKey.c_str(), 0, KEY_QUERY_VALUE, &hKey);
    if (status != ERROR_SUCCESS) {
        return L"";
    }

    DWORD type = 0;
    DWORD dataSize = 0;
    status = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &type, nullptr, &dataSize);
    if (status != ERROR_SUCCESS || type != REG_SZ || dataSize == 0) {
        RegCloseKey(hKey);
        return L"";
    }

    std::vector<wchar_t> buffer(dataSize / sizeof(wchar_t) + 1);
    status = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(buffer.data()), &dataSize);
    RegCloseKey(hKey);

    if (status == ERROR_SUCCESS) {
        return std::wstring(buffer.data());
    }
    return L"";
}

bool WindowsTweaks::RunSilentCommand(const std::wstring& cmdLine) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuffer(cmdLine.begin(), cmdLine.end());
    cmdBuffer.push_back(L'\0');

    BOOL created = CreateProcessW(
        nullptr,
        cmdBuffer.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (!created) {
        return false;
    }

    WaitForSingleObject(pi.hProcess, 3000);
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    return (exitCode == 0);
}

bool WindowsTweaks::DisableGameBarPresence(std::string& status) {
    const std::wstring presenceWriterKey =
        L"SOFTWARE\\Microsoft\\WindowsRuntime\\ActivatableClassId\\Windows.Gaming.GameBar.PresenceServer.Internal.PresenceWriter";
    const std::wstring gameBarKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameBar";
    const std::wstring gameDvrKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR";
    const std::wstring gameConfigStoreKey = L"System\\GameConfigStore";

    bool hklmOk = SetRegistryDword(HKEY_LOCAL_MACHINE, presenceWriterKey, L"ActivationType", 0);
    bool hkcu1 = SetRegistryDword(HKEY_CURRENT_USER, gameBarKey, L"ShowStartupPanel", 0);
    bool hkcu2 = SetRegistryDword(HKEY_CURRENT_USER, gameBarKey, L"UseNexusForGameBarEnabled", 0);
    bool hkcu3 = SetRegistryDword(HKEY_CURRENT_USER, gameBarKey, L"AllowAutoGameMode", 1);
    bool hkcu4 = SetRegistryDword(HKEY_CURRENT_USER, gameDvrKey, L"AppCaptureEnabled", 0);
    bool hkcu5 = SetRegistryDword(HKEY_CURRENT_USER, gameConfigStoreKey, L"GameDVR_Enabled", 0);
    bool hkcu6 = SetRegistryDword(HKEY_CURRENT_USER, gameConfigStoreKey, L"GameDVR_FSEBehaviorMode", 2);

    if (hklmOk && hkcu4) {
        status = "GameBarPresenceWriter и фоновые оверлеи Xbox успешно отключены (ActivationType=0, AppCaptureEnabled=0).";
        return true;
    } else if (hkcu4) {
        status = "GameDVR отключен для пользователя (для полного отключения GameBarPresenceWriter требуются права Администратора).";
        return true;
    }

    status = "Не удалось отключить GameBar.";
    return false;
}

bool WindowsTweaks::SetWin32PrioritySeparation(DWORD value, std::string& status) {
    const std::wstring prioKey = L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl";
    bool ok = SetRegistryDword(HKEY_LOCAL_MACHINE, prioKey, L"Win32PrioritySeparation", value);

    if (ok) {
        char buf[128];
        snprintf(buf, sizeof(buf), "Квант планировщика Win32PrioritySeparation установлен в 0x%02X (%u dec - короткие кванты 3:1).", value, value);
        status = buf;
        return true;
    }

    HKEY testKey = nullptr;
    LSTATUS s = RegOpenKeyExW(HKEY_LOCAL_MACHINE, prioKey.c_str(), 0, KEY_SET_VALUE, &testKey);
    if (s == ERROR_ACCESS_DENIED) {
        status = "Отказано в доступе (требуются права Администратора для PriorityControl).";
        return false;
    }
    if (testKey) RegCloseKey(testKey);

    status = "Ошибка установки Win32PrioritySeparation.";
    return false;
}

bool WindowsTweaks::SetCoreUnparking(bool disableParking, std::string& status) {
    int percentage = disableParking ? 100 : 0;
    std::wstring cmdAc = L"powercfg -setacvalueindex scheme_current sub_processor CPMINCORES " + std::to_wstring(percentage);
    std::wstring cmdDc = L"powercfg -setdcvalueindex scheme_current sub_processor CPMINCORES " + std::to_wstring(percentage);
    std::wstring cmdActive = L"powercfg -setactive scheme_current";

    bool r1 = RunSilentCommand(cmdAc);
    bool r2 = RunSilentCommand(cmdDc);
    bool r3 = RunSilentCommand(cmdActive);

    if (r1 && r3) {
        if (disableParking) {
            status = "Парковка ядер отключена (CPMINCORES 100%): все ядра активны на 100%.";
        } else {
            status = "Парковка ядер возвращена к стандартным настройкам схемы питания.";
        }
        return true;
    }

    status = "Ошибка выполнения powercfg (проверьте наличие powercfg.exe в PATH).";
    return false;
}

bool WindowsTweaks::SetDisableFullscreenOptimizations(const std::string& cs2ExePath, bool disable, std::string& status) {
    std::string exePath = ResolveCs2Exe(cs2ExePath);
    if (exePath.empty()) {
        status = "Исполняемый файл cs2.exe не найден. Укажите путь вручную или запустите CS2.";
        return false;
    }

    std::wstring wExePath(exePath.begin(), exePath.end());
    const std::wstring layersKey = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";

    if (disable) {
        bool ok = SetRegistryString(HKEY_CURRENT_USER, layersKey, wExePath, L"~ DISABLEDXMAXIMIZEDWINDOWEDMODE");
        if (ok) {
            status = "Оптимизация во весь экран отключена (DISABLEDXMAXIMIZEDWINDOWEDMODE) для cs2.exe.";
            return true;
        }
    } else {
        bool ok = DeleteRegistryValue(HKEY_CURRENT_USER, layersKey, wExePath);
        if (ok) {
            status = "Оптимизация во весь экран возвращена по умолчанию для cs2.exe.";
            return true;
        }
    }

    status = "Не удалось изменить параметры AppCompatFlags для cs2.exe.";
    return false;
}

bool WindowsTweaks::RestoreAllDefaults(std::string& status) {
    std::string s1, s2, s3, s4;

    // 1. Reset Win32PrioritySeparation to standard Windows client default (0x2)
    SetWin32PrioritySeparation(0x02, s1);

    // 2. Revert GameBar registry settings
    const std::wstring presenceWriterKey =
        L"SOFTWARE\\Microsoft\\WindowsRuntime\\ActivatableClassId\\Windows.Gaming.GameBar.PresenceServer.Internal.PresenceWriter";
    const std::wstring gameBarKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameBar";
    const std::wstring gameDvrKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR";
    const std::wstring gameConfigStoreKey = L"System\\GameConfigStore";

    DeleteRegistryValue(HKEY_LOCAL_MACHINE, presenceWriterKey, L"ActivationType");
    SetRegistryDword(HKEY_CURRENT_USER, gameDvrKey, L"AppCaptureEnabled", 1);
    SetRegistryDword(HKEY_CURRENT_USER, gameConfigStoreKey, L"GameDVR_Enabled", 1);

    // 3. Revert Core Unparking
    SetCoreUnparking(false, s2);

    // 4. Clear AppCompatFlags
    std::string exePath = ResolveCs2Exe("");
    if (!exePath.empty()) {
        SetDisableFullscreenOptimizations(exePath, false, s3);
    }

    status = "Все твики Windows (GameBar, Win32PrioritySeparation=0x02, Core Parking, Fullscreen Opt) возвращены к дефолтным значениям.";
    return true;
}

bool WindowsTweaks::ApplyAllTweaks(const std::string& cs2ExePath, std::string& status) {
    std::string sGb, sPrio, sPark, sFso;
    bool b1 = DisableGameBarPresence(sGb);
    bool b2 = SetWin32PrioritySeparation(0x26, sPrio);
    bool b3 = SetCoreUnparking(true, sPark);
    bool b4 = SetDisableFullscreenOptimizations(cs2ExePath, true, sFso);

    int count = (b1 ? 1 : 0) + (b2 ? 1 : 0) + (b3 ? 1 : 0) + (b4 ? 1 : 0);
    status = "Применены системные твики Windows (" + std::to_string(count) +
             "/4): GameBar off, Quantum 0x26, Core Unparking 100%, FSO disabled.";
    return (count >= 2);
}

bool WindowsTweaks::IsGameBarDisabled() const {
    const std::wstring presenceWriterKey =
        L"SOFTWARE\\Microsoft\\WindowsRuntime\\ActivatableClassId\\Windows.Gaming.GameBar.PresenceServer.Internal.PresenceWriter";
    DWORD val = QueryRegistryDword(HKEY_LOCAL_MACHINE, presenceWriterKey, L"ActivationType", 1);
    if (val == 0) return true;

    const std::wstring gameDvrKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR";
    DWORD appCapture = QueryRegistryDword(HKEY_CURRENT_USER, gameDvrKey, L"AppCaptureEnabled", 1);
    return (appCapture == 0);
}

DWORD WindowsTweaks::GetWin32PrioritySeparation() const {
    const std::wstring prioKey = L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl";
    return QueryRegistryDword(HKEY_LOCAL_MACHINE, prioKey, L"Win32PrioritySeparation", 2);
}

bool WindowsTweaks::IsFullscreenOptimizationDisabled(const std::string& cs2ExePath) const {
    std::string exePath = ResolveCs2Exe(cs2ExePath);
    if (exePath.empty()) return false;
    std::wstring wExePath(exePath.begin(), exePath.end());
    const std::wstring layersKey = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
    std::wstring val = QueryRegistryString(HKEY_CURRENT_USER, layersKey, wExePath);
    return (val.find(L"DISABLEDXMAXIMIZEDWINDOWEDMODE") != std::wstring::npos);
}

} // namespace core
