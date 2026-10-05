#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <cstdint>

namespace core {

class MemoryCleaner {
public:
    static MemoryCleaner& Get();

    // R4: Standby List cache purge via NtSetSystemInformation (80, 4)
    bool PurgeStandbyList();

    // R4: Working set trimming via EmptyWorkingSet / SetProcessWorkingSetSize, strictly excluding cs2.exe
    bool FlushWorkingSets(const std::vector<std::string>& excludedProcesses = {});

    // R4: Auto-ISLC background monitoring thread
    void StartAutoCleaner(uint64_t thresholdBytes = 1536ULL * 1024 * 1024, uint32_t intervalMs = 30000);
    void StopAutoCleaner();
    bool IsAutoCleanerRunning() const;

    // Telemetry queries & manual cleanup helper
    uint64_t GetFreeMemoryBytes() const;
    bool CleanNow(uint64_t& freedMb, std::string& statusMsg);

private:
    MemoryCleaner();
    ~MemoryCleaner();

    MemoryCleaner(const MemoryCleaner&) = delete;
    MemoryCleaner& operator=(const MemoryCleaner&) = delete;

    typedef LONG NTSTATUS;
    typedef NTSTATUS(NTAPI* pfnNtSetSystemInformation)(
        ULONG SystemInformationClass,
        PVOID SystemInformation,
        ULONG SystemInformationLength
    );

    pfnNtSetSystemInformation m_pfnNtSetSystemInformation = nullptr;
    HMODULE m_hNtDll = nullptr;

    std::atomic<bool> m_autoRunning{ false };
    std::atomic<uint64_t> m_thresholdBytes{ 1536ULL * 1024 * 1024 };
    std::atomic<uint32_t> m_intervalMs{ 30000 };

    std::thread m_autoThread;
    std::mutex m_autoMutex;
    std::condition_variable m_autoCv;

    bool AcquirePrivilege(const wchar_t* privilegeName);
    void AutoCleanerWorker();
};

} // namespace core
