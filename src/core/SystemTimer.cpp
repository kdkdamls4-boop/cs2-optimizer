#include "SystemTimer.hpp"
#include <tlhelp32.h>
#include <chrono>

namespace core {

SystemTimer& SystemTimer::Get() {
    static SystemTimer instance;
    return instance;
}

SystemTimer::SystemTimer() {
    Initialize();
}

SystemTimer::~SystemTimer() {
    Shutdown();
}

bool SystemTimer::Initialize() {
    if (m_initialized.load()) {
        return true;
    }

    m_hNtDll = GetModuleHandleW(L"ntdll.dll");
    if (!m_hNtDll) {
        m_hNtDll = LoadLibraryW(L"ntdll.dll");
    }

    if (m_hNtDll) {
        m_pfnNtSetTimerResolution = reinterpret_cast<pfnNtSetTimerResolution>(
            GetProcAddress(m_hNtDll, "NtSetTimerResolution")
        );
        m_pfnNtQueryTimerResolution = reinterpret_cast<pfnNtQueryTimerResolution>(
            GetProcAddress(m_hNtDll, "NtQueryTimerResolution")
        );
    }

    m_initialized.store(true);
    return true;
}

void SystemTimer::Shutdown() {
    StopDynamicFocusTracking();
    if (m_is05msActive.load()) {
        SetResolution05ms(false);
    }
    m_initialized.store(false);
}

bool SystemTimer::SetGlobalTimerResolutionRequests() {
    HKEY hKey = nullptr;
    const wchar_t* subKey = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel";

    LSTATUS status = RegOpenKeyExW(HKEY_LOCAL_MACHINE, subKey, 0, KEY_SET_VALUE, &hKey);
    if (status != ERROR_SUCCESS) {
        // Attempt create/open if elevated
        status = RegCreateKeyExW(HKEY_LOCAL_MACHINE, subKey, 0, nullptr,
            REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hKey, nullptr);
    }

    if (status == ERROR_SUCCESS) {
        DWORD value = 1;
        LSTATUS setStatus = RegSetValueExW(
            hKey,
            L"GlobalTimerResolutionRequests",
            0,
            REG_DWORD,
            reinterpret_cast<const BYTE*>(&value),
            sizeof(value)
        );
        RegCloseKey(hKey);
        return (setStatus == ERROR_SUCCESS);
    }

    return false;
}

bool SystemTimer::SetResolution05ms(bool enable) {
    if (!m_initialized.load()) {
        Initialize();
    }

    if (enable) {
        if (m_is05msActive.load()) {
            return true;
        }

        bool ntSuccess = false;
        if (m_pfnNtSetTimerResolution) {
            ULONG currentResolution = 0;
            // 5000 in 100ns units = 500,000 ns = 0.5 ms
            NTSTATUS status = m_pfnNtSetTimerResolution(5000, TRUE, &currentResolution);
            ntSuccess = (status == 0); // STATUS_SUCCESS
        }

        // Win32 fallback / complement for broader scheduler alignment
        MMRESULT mmRes = timeBeginPeriod(1);
        if (mmRes == TIMERR_NOERROR) {
            m_timePeriodActive.store(true);
        }

        if (ntSuccess || m_timePeriodActive.load()) {
            m_is05msActive.store(true);
            return true;
        }

        return false;
    } else {
        if (!m_is05msActive.load()) {
            return true;
        }

        if (m_pfnNtSetTimerResolution) {
            ULONG currentResolution = 0;
            m_pfnNtSetTimerResolution(5000, FALSE, &currentResolution);
        }

        if (m_timePeriodActive.load()) {
            timeEndPeriod(1);
            m_timePeriodActive.store(false);
        }

        m_is05msActive.store(false);
        return true;
    }
}

bool SystemTimer::Is05msActive() const {
    return m_is05msActive.load();
}

double SystemTimer::GetCurrentResolutionMs() const {
    if (m_pfnNtQueryTimerResolution) {
        ULONG minRes = 0;
        ULONG maxRes = 0;
        ULONG curRes = 0;
        if (m_pfnNtQueryTimerResolution(&minRes, &maxRes, &curRes) == 0 && curRes > 0) {
            // curRes is in 100-nanosecond units (10,000 units = 1.0 ms)
            return static_cast<double>(curRes) / 10000.0;
        }
    }

    return m_is05msActive.load() ? 0.5 : 15.625;
}

bool SystemTimer::ForceHighResolution(bool enable) {
    return SetResolution05ms(enable);
}

void SystemTimer::SetTargetProcess(DWORD pid) {
    m_targetPid.store(pid);
}

DWORD SystemTimer::GetTargetProcess() const {
    return m_targetPid.load();
}

bool SystemTimer::IsWindowFocused() const {
    return m_isWindowFocused.load();
}

bool SystemTimer::IsTrackingRunning() const {
    return m_trackingRunning.load();
}

bool SystemTimer::CheckTargetFocus() {
    HWND hForeground = GetForegroundWindow();
    if (!hForeground) {
        return false;
    }

    DWORD fgPid = 0;
    GetWindowThreadProcessId(hForeground, &fgPid);
    if (fgPid == 0) {
        return false;
    }

    DWORD target = m_targetPid.load();
    if (target != 0 && fgPid == target) {
        return true;
    }

    // If target PID is not yet bound or CS2 restarted, query process snapshot to match cs2.exe
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (pe.th32ProcessID == fgPid && _wcsicmp(pe.szExeFile, L"cs2.exe") == 0) {
                    m_targetPid.store(fgPid);
                    CloseHandle(snap);
                    return true;
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }

    return false;
}

void SystemTimer::TrackingWorker() {
    while (m_trackingRunning.load()) {
        bool focused = CheckTargetFocus();
        m_isWindowFocused.store(focused);

        if (focused) {
            if (!m_is05msActive.load()) {
                SetResolution05ms(true);
            }
        } else {
            if (m_is05msActive.load()) {
                SetResolution05ms(false);
            }
        }

        std::unique_lock<std::mutex> lock(m_trackingMutex);
        m_trackingCv.wait_for(lock, std::chrono::milliseconds(250), [this] {
            return !m_trackingRunning.load();
        });
    }
}

void SystemTimer::StartDynamicFocusTracking(DWORD targetPid) {
    if (targetPid != 0) {
        m_targetPid.store(targetPid);
    }

    if (m_trackingRunning.load()) {
        return;
    }

    m_trackingRunning.store(true);
    m_trackingThread = std::thread(&SystemTimer::TrackingWorker, this);
}

void SystemTimer::StopDynamicFocusTracking() {
    if (!m_trackingRunning.load()) {
        return;
    }

    m_trackingRunning.store(false);
    m_trackingCv.notify_all();

    if (m_trackingThread.joinable()) {
        m_trackingThread.join();
    }

    m_isWindowFocused.store(false);
    // Reset timer to OS default upon stopping focus tracker
    if (m_is05msActive.load()) {
        SetResolution05ms(false);
    }
}

} // namespace core
