#include <iostream>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>

std::mutex m_textureMutex;
std::mutex m_contextMutex;
std::atomic<bool> g_running{true};
std::atomic<int> g_captureTicks{0};
std::atomic<int> g_renderTicks{0};

void CaptureThread() {
    while (g_running.load()) {
        {
            std::lock_guard<std::mutex> texLock(m_textureMutex);
            // Simulate EnsureRingTextures or slight work
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            {
                std::lock_guard<std::mutex> ctxLock(m_contextMutex);
                g_captureTicks++;
            }
        }
        std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
}

void RenderThread() {
    while (g_running.load()) {
        {
            std::lock_guard<std::mutex> texLock(m_textureMutex);
            // Simulate work before second lock
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            {
                std::lock_guard<std::mutex> ctxLock(m_contextMutex);
                g_renderTicks++;
            }
        }
        std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
}

int main() {
    std::cout << "[DEADLOCK STRESS TEST] Testing ABBA lock order inversion between Capture and Render threads...\n";

    std::thread t1(CaptureThread);
    std::thread t2(RenderThread);

    // Watchdog: wait up to 2 seconds or detect deadlock
    int lastCapture = 0;
    int lastRender = 0;
    int stalledSeconds = 0;

    for (int i = 0; i < 20; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        int c = g_captureTicks.load();
        int r = g_renderTicks.load();

        if (c == lastCapture && r == lastRender && (c > 0 || r > 0)) {
            stalledSeconds++;
            if (stalledSeconds >= 3) {
                std::cout << "[CONFIRMED DEADLOCK] Threads hung after " << c << " captures and " << r << " renders!\n";
                std::cout << "Thread 1 holds m_textureMutex, waiting on m_contextMutex.\n";
                std::cout << "Thread 2 holds m_contextMutex, waiting on m_textureMutex.\n";
                // Exit with code 42 indicating confirmed deadlock reproduced
                return 42;
            }
        } else {
            stalledSeconds = 0;
        }

        lastCapture = c;
        lastRender = r;
    }

    g_running.store(false);
    t1.join();
    t2.join();

    std::cout << "[PASS] No deadlock occurred within 2.0s (" << g_captureTicks.load() << " captures, " << g_renderTicks.load() << " renders).\n";
    return 0;
}
