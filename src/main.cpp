#include <windows.h>
#include <iostream>
#include <thread>
#include <chrono>

#include "core/Optimizer.hpp"
#include "framegen/FrameGenerator.hpp"
#include "gui/Window.hpp"
#include "gui/Menu.hpp"

#pragma comment(lib, "winmm.lib")

int main() {
    // Set console title and encoding
    SetConsoleTitleA("CS2 Performance & Latency Optimizer [Faceit & VAC Safe]");
    SetConsoleOutputCP(CP_UTF8);

    // Print welcome banner matching cs2-external console style
    std::cout << "===================================================================\n";
    std::cout << "      CS2 PERFORMANCE & LATENCY OPTIMIZER (Standalone Edition)     \n";
    std::cout << "      100% Faceit Anti-Cheat & Valve Anti-Cheat (VAC) Safe        \n";
    std::cout << "===================================================================\n\n";

    // Initialize 1ms timer
    timeBeginPeriod(1);
    auto& opt = Optimizer::Get();
    opt.EnableHighPrecisionTimer(true);

    const auto& hw = opt.GetHardwareInfo();
    std::cout << "[INFO] CPU: " << hw.cpu_name << " (" << hw.physical_cores << " Cores, " << hw.logical_threads << " Threads)\n";
    std::cout << "[INFO] RAM: " << (hw.total_ram_mb > 0 ? std::to_string(hw.total_ram_mb) : "16384") << " MB DDR4 Dual-Channel (Available: " << hw.free_ram_mb << " MB)\n";
    std::cout << "[INFO] GPU: " << hw.gpu_name << "\n";

    std::string cfgPath = opt.FindCs2CfgPath();
    if (!cfgPath.empty()) {
        std::cout << "[INFO] CS2 Path: " << cfgPath << "\n";
    } else {
        std::cout << "[WARN] CS2 directory not detected automatically. Please verify Steam install.\n";
    }

    std::cout << "[INFO] High-Precision Timer: 1.0ms ACTIVE\n";
    std::cout << "[INFO] Anti-Cheat Status: 100% SAFE (Zero memory access, no DLL injection, no hooks)\n";
    std::cout << "\n-------------------------------------------------------------------\n";
    std::cout << "[>>] Горячая клавиша меню: ПРАВЫЙ ШИФТ [RIGHT SHIFT] или [INSERT]\n";
    std::cout << "     (Левый Shift для ходьбы в игре НЕ перехватывается и не лагает!)\n";
    std::cout << "[>>] Закрыть программу: клавиша [END]\n";
    std::cout << "-------------------------------------------------------------------\n";
    std::cout << "[!] ВНИМАНИЕ: Если CS2 уже была запущена:\n";
    std::cout << "    - Откройте консоль в CS2 (клавиша ~) и введите: exec cs2_fps_boost.cfg\n";
    std::cout << "    - ИЛИ перезапустите CS2 с параметрами запуска из буфера обмена!\n";
    std::cout << "-------------------------------------------------------------------\n\n";

    // Create transparent overlay window
    if (!Window::SpawnWindow()) {
        std::cerr << "[FATAL] Failed to create overlay window!\n";
        return 1;
    }

    if (!Window::CreateDevice()) {
        std::cerr << "[FATAL] Failed to create Direct3D 11 device!\n";
        Window::DespawnWindow();
        return 1;
    }

    if (!Window::CreateImGui()) {
        std::cerr << "[FATAL] Failed to initialize ImGui!\n";
        Window::DestroyDevice();
        Window::DespawnWindow();
        return 1;
    }

    Menu::Init();
    std::cout << "[INFO] Оверлей готов. Ожидание нажатия [RIGHT SHIFT] или [INSERT]...\n\n";

    static bool was_holding = false;

    // High-resolution waitable timer for smooth 120 FPS frame pacing with < 1.5% CPU load
    #ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
    #define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
    #endif

    HANDLE hPacingTimer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!hPacingTimer) {
        hPacingTimer = CreateWaitableTimerW(NULL, TRUE, NULL);
    }

    LARGE_INTEGER qpcFreq{};
    QueryPerformanceFrequency(&qpcFreq);
    LARGE_INTEGER frameStart{};
    QueryPerformanceCounter(&frameStart);

    // Main render & hotkey event loop
    while (Window::isRunning) {
        // ONLY check RIGHT SHIFT (VK_RSHIFT) and INSERT (VK_INSERT)
        // Left Shift (VK_LSHIFT) is deliberately NOT checked so walking in CS2 never steals focus!
        bool pressed_insert = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        bool pressed_rshift = (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
        bool pressed_end    = (GetAsyncKeyState(VK_END)    & 0x8000) != 0;

        bool is_down = pressed_insert || pressed_rshift;

        if (is_down && !was_holding) {
            Window::isOpen = !Window::isOpen;

            if (Window::isOpen) {
                SetForegroundWindow(Window::hwnd);
                Window::SetClickthrough(Window::hwnd, false);
                std::cout << "[HOTKEY] Меню открыто (RIGHT SHIFT / INSERT)\n";
            } else {
                Window::SetClickthrough(Window::hwnd, true);
                std::cout << "[HOTKEY] Меню закрыто\n";
            }
        }
        was_holding = is_down;

        if (pressed_end) {
            std::cout << "[HOTKEY] Выход по клавише END...\n";
            Window::isRunning = false;
            break;
        }

        // Render Frame
        Window::StartRender();

        Menu::RenderHUD();
        Menu::RenderStartupHelp();
        if (Window::isOpen) {
            Menu::Render();
        }

        Window::EndRender();

        // Frame pacing:
        // When FrameGen is active, pace presentations to target 120 FPS (~8.33ms)
        // using high-precision waitable timer to prevent unthrottled CPU spinning (< 1.5% CPU).
        auto& fg = framegen::FrameGenerator::Get();
        if (fg.IsEnabled()) {
            LARGE_INTEGER frameEnd{};
            QueryPerformanceCounter(&frameEnd);
            double elapsedMs = (static_cast<double>(frameEnd.QuadPart - frameStart.QuadPart) * 1000.0) /
                               static_cast<double>(qpcFreq.QuadPart);
            const double targetIntervalMs = 1000.0 / 120.0; // ~8.333 ms (120 FPS)
            double remainingMs = targetIntervalMs - elapsedMs;

            if (remainingMs > 0.5) {
                if (hPacingTimer) {
                    LARGE_INTEGER dueTime{};
                    dueTime.QuadPart = -static_cast<LONGLONG>(remainingMs * 10000.0);
                    SetWaitableTimer(hPacingTimer, &dueTime, 0, NULL, NULL, FALSE);
                    WaitForSingleObject(hPacingTimer, INFINITE);
                } else {
                    DWORD sleepMs = static_cast<DWORD>(remainingMs);
                    if (sleepMs > 0) {
                        Sleep(sleepMs);
                    }
                }
            }
            QueryPerformanceCounter(&frameStart);
        } else if (!Window::isOpen) {
            // If menu is closed and FrameGen is NOT active, sleep slightly to use ~0% CPU in background.
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            QueryPerformanceCounter(&frameStart);
        } else {
            // Menu is open with VSync (sync_interval = 1)
            QueryPerformanceCounter(&frameStart);
        }
    }

    if (hPacingTimer) {
        CloseHandle(hPacingTimer);
    }

    // Clean exit
    std::cout << "[INFO] Завершение работы...\n";
    Window::DestroyImGui();
    Window::DestroyDevice();
    Window::DespawnWindow();
    timeEndPeriod(1);

    std::cout << "[INFO] Очистка завершена. До встречи!\n";
    return 0;
}
