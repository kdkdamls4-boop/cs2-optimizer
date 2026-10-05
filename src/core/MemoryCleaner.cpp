#include "MemoryCleaner.hpp"
#include <tlhelp32.h>
#include <psapi.h>
#include <algorithm>
#include <chrono>

namespace core {

MemoryCleaner& MemoryCleaner::Get() {
    static MemoryCleaner instance;
    return instance;
}

MemoryCleaner::MemoryCleaner() {
    m_hNtDll = GetModuleHandleW(L"ntdll.dll");
    if (!m_hNtDll) {
        m_hNtDll = LoadLibraryW(L"ntdll.dll");
    }

    if (m_hNtDll) {
        m_pfnNtSetSystemInformation = reinterpret_cast<pfnNtSetSystemInformation>(
            GetProcAddress(m_hNtDll, "NtSetSystemInformation")
        );
    }
}

MemoryCleaner::~MemoryCleaner() {
    StopAutoCleaner();
}

bool MemoryCleaner::AcquirePrivilege(const wchar_t* privilegeName) {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        return false;
    }

    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    if (!LookupPrivilegeValueW(nullptr, privilegeName, &tp.Privileges[0].Luid)) {
        CloseHandle(hToken);
        return false;
    }

    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    BOOL res = AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    DWORD err = GetLastError();
    CloseHandle(hToken);

    return (res != FALSE && err != ERROR_NOT_ALL_ASSIGNED);
}

bool MemoryCleaner::PurgeStandbyList() {
    // Acquire required privileges for native memory management
    AcquirePrivilege(L"SeProfileSingleProcessPrivilege");
    AcquirePrivilege(L"SeIncreaseQuotaPrivilege");

    if (!m_pfnNtSetSystemInformation) {
        if (!m_hNtDll) {
            m_hNtDll = GetModuleHandleW(L"ntdll.dll");
            if (!m_hNtDll) m_hNtDll = LoadLibraryW(L"ntdll.dll");
        }
        if (m_hNtDll) {
            m_pfnNtSetSystemInformation = reinterpret_cast<pfnNtSetSystemInformation>(
                GetProcAddress(m_hNtDll, "NtSetSystemInformation")
            );
        }
    }

    if (m_pfnNtSetSystemInformation) {
        // SystemMemoryListInformation = 80, MemoryPurgeStandbyList = 4
        ULONG command = 4;
        NTSTATUS status = m_pfnNtSetSystemInformation(80, &command, sizeof(command));
        if (status == 0) { // STATUS_SUCCESS
            return true;
        }
    }

    return false;
}

bool MemoryCleaner::FlushWorkingSets(const std::vector<std::string>& excludedProcesses) {
    // 1. Trim working set of optimizer process itself
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    EmptyWorkingSet(GetCurrentProcess());

    // 2. Build comprehensive exclusion list (cs2.exe is strictly excluded)
    std::vector<std::wstring> excluded = {
        L"cs2.exe",
        L"csrss.exe",
        L"dwm.exe",
        L"explorer.exe",
        L"services.exe",
        L"lsass.exe",
        L"smss.exe",
        L"audiodg.exe",
        L"system",
        L"lghub.exe",
        L"razersynapse.exe",
        L"steelseriesgg.exe",
        L"icue.exe"
    };

    for (const auto& item : excludedProcesses) {
        std::wstring witem(item.begin(), item.end());
        std::transform(witem.begin(), witem.end(), witem.begin(), ::towlower);
        excluded.push_back(witem);
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return false;
    }

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID <= 4 || pe.th32ProcessID == GetCurrentProcessId()) {
                continue;
            }

            std::wstring procName = pe.szExeFile;
            std::transform(procName.begin(), procName.end(), procName.begin(), ::towlower);

            bool isExcluded = false;
            for (const auto& ex : excluded) {
                if (procName == ex) {
                    isExcluded = true;
                    break;
                }
            }

            if (isExcluded) {
                continue;
            }

            HANDLE hProc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (hProc) {
                EmptyWorkingSet(hProc);
                SetProcessWorkingSetSize(hProc, (SIZE_T)-1, (SIZE_T)-1);
                CloseHandle(hProc);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    return true;
}

uint64_t MemoryCleaner::GetFreeMemoryBytes() const {
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        return mem.ullAvailPhys;
    }
    return 0;
}

bool MemoryCleaner::CleanNow(uint64_t& freedMb, std::string& statusMsg) {
    uint64_t beforeBytes = GetFreeMemoryBytes();

    bool standbyPurged = PurgeStandbyList();
    bool workingSetsFlushed = FlushWorkingSets();

    uint64_t afterBytes = GetFreeMemoryBytes();
    freedMb = (afterBytes > beforeBytes) ? ((afterBytes - beforeBytes) / (1024 * 1024)) : 0;

    statusMsg = "Память очищена (освобождено " + std::to_string(freedMb) + " МБ). Standby list: " +
                (standbyPurged ? "очищен" : "пропущен (требуются права администратора)") +
                ", Working sets: " + (workingSetsFlushed ? "оптимизированы" : "пропущены") + ".";

    return (standbyPurged || workingSetsFlushed);
}

void MemoryCleaner::AutoCleanerWorker() {
    while (m_autoRunning.load()) {
        {
            std::unique_lock<std::mutex> lock(m_autoMutex);
            m_autoCv.wait_for(lock, std::chrono::milliseconds(m_intervalMs.load()), [this] {
                return !m_autoRunning.load();
            });
        }

        if (!m_autoRunning.load()) {
            break;
        }

        uint64_t freeBytes = GetFreeMemoryBytes();
        if (freeBytes < m_thresholdBytes.load()) {
            PurgeStandbyList();
            FlushWorkingSets();
        }
    }
}

void MemoryCleaner::StartAutoCleaner(uint64_t thresholdBytes, uint32_t intervalMs) {
    m_thresholdBytes.store(thresholdBytes);
    m_intervalMs.store(intervalMs);

    if (m_autoRunning.load()) {
        return;
    }

    m_autoRunning.store(true);
    m_autoThread = std::thread(&MemoryCleaner::AutoCleanerWorker, this);
}

void MemoryCleaner::StopAutoCleaner() {
    if (!m_autoRunning.load()) {
        return;
    }

    m_autoRunning.store(false);
    m_autoCv.notify_all();

    if (m_autoThread.joinable()) {
        m_autoThread.join();
    }
}

bool MemoryCleaner::IsAutoCleanerRunning() const {
    return m_autoRunning.load();
}

} // namespace core
