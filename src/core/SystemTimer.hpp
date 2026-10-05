#pragma once

#include <windows.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>

namespace core {

class SystemTimer {
public:
    static SystemTimer& Get();

    bool Initialize();
    void Shutdown();

    // R2: Set 0.5 ms timer resolution (5000 in 100ns units), fallback to timeBeginPeriod(1)
    bool SetResolution05ms(bool enable);
    bool Is05msActive() const;

    // R2: Dynamic focus tracking thread for target process (cs2.exe)
    void StartDynamicFocusTracking(DWORD targetPid = 0);
    void StopDynamicFocusTracking();
    bool IsWindowFocused() const;

    // Helper & configuration methods
    void SetTargetProcess(DWORD pid);
    DWORD GetTargetProcess() const;
    double GetCurrentResolutionMs() const;
    bool ForceHighResolution(bool enable);
    bool SetGlobalTimerResolutionRequests();
    bool IsTrackingRunning() const;

private:
    SystemTimer();
    ~SystemTimer();

    SystemTimer(const SystemTimer&) = delete;
    SystemTimer& operator=(const SystemTimer&) = delete;

    typedef LONG NTSTATUS;
    typedef NTSTATUS(NTAPI* pfnNtSetTimerResolution)(
        ULONG DesiredResolution,
        BOOLEAN SetResolution,
        PULONG CurrentResolution
    );
    typedef NTSTATUS(NTAPI* pfnNtQueryTimerResolution)(
        PULONG MinimumResolution,
        PULONG MaximumResolution,
        PULONG CurrentResolution
    );

    pfnNtSetTimerResolution m_pfnNtSetTimerResolution = nullptr;
    pfnNtQueryTimerResolution m_pfnNtQueryTimerResolution = nullptr;
    HMODULE m_hNtDll = nullptr;

    std::atomic<bool> m_initialized{ false };
    std::atomic<bool> m_is05msActive{ false };
    std::atomic<bool> m_timePeriodActive{ false };
    std::atomic<bool> m_trackingRunning{ false };
    std::atomic<bool> m_isWindowFocused{ false };
    std::atomic<DWORD> m_targetPid{ 0 };

    std::thread m_trackingThread;
    std::mutex m_trackingMutex;
    std::condition_variable m_trackingCv;

    void TrackingWorker();
    bool CheckTargetFocus();
};

} // namespace core
