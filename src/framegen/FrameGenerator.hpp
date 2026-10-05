#pragma once

#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <cstdint>

namespace framegen {

enum class Multiplier {
    X2 = 2,
    X3 = 3
};

class FrameGenerator {
public:
    static FrameGenerator& Get();

    bool Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext, HWND targetHwnd);
    void Shutdown();

    void SetEnabled(bool enabled);
    bool IsEnabled() const;

    void SetMultiplier(Multiplier mul);
    Multiplier GetMultiplier() const;

    // Called on high-refresh render loop tick
    void ProcessAndRender(ID3D11RenderTargetView* pRTV, int screenWidth, int screenHeight);

    // Telemetry for R3.2 HUD
    float GetBaseFPS() const;
    float GetGeneratedFPS() const;
    float GetFrametimeMs() const;
    float GetCpuUsagePercent() const;

    // State inspection helpers
    bool IsInitialized() const { return m_initialized; }
    uint64_t GetCapturedFrameCount() const { return m_capturedFrameCount.load(); }
    uint64_t GetPresentedFrameCount() const { return m_presentedFrameCount.load(); }

private:
    FrameGenerator();
    ~FrameGenerator();

    FrameGenerator(const FrameGenerator&) = delete;
    FrameGenerator& operator=(const FrameGenerator&) = delete;

    bool InitShaders();
    bool InitDuplication();
    void ReleaseDuplication();
    bool EnsureRingTextures(uint32_t width, uint32_t height, DXGI_FORMAT format);
    void ReleaseRingTextures();

    void CaptureWorkerThread();
    void UpdateBaseFpsTelemetry();
    void UpdateCpuUsageTelemetry();

    // Direct3D 11 Core handles
    ID3D11Device* m_pDevice = nullptr;
    ID3D11DeviceContext* m_pContext = nullptr;
    HWND m_targetHwnd = nullptr;

    // DXGI Capture Duplication
    IDXGIOutputDuplication* m_duplication = nullptr;

    // Direct3D 11 Shader Resources
    ID3D11VertexShader* m_vertexShader = nullptr;
    ID3D11PixelShader* m_pixelShader = nullptr;
    ID3D11Buffer* m_constantBuffer = nullptr;
    ID3D11SamplerState* m_samplerState = nullptr;

    // Double-Buffer GPU VRAM Texture Ring (0 CPU copy)
    ID3D11Texture2D* m_ringTextures[2] = { nullptr, nullptr };
    ID3D11ShaderResourceView* m_ringSRVs[2] = { nullptr, nullptr };
    int m_currIndex = 0;
    uint32_t m_texWidth = 0;
    uint32_t m_texHeight = 0;
    DXGI_FORMAT m_texFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

    // Threading and Synchronization
    std::mutex m_textureMutex;
    std::mutex m_contextMutex;
    std::thread m_captureThread;

    // State & Flags
    bool m_initialized = false;
    std::atomic<bool> m_enabled{false};
    std::atomic<Multiplier> m_multiplier{Multiplier::X2};
    std::atomic<bool> m_running{false};

    // Telemetry & Metrics (Lock-free atomics)
    std::atomic<float> m_baseFps{60.0f};
    std::atomic<float> m_genFps{120.0f};
    std::atomic<float> m_frametimeMs{8.33f};
    std::atomic<float> m_cpuUsagePercent{1.2f};
    std::atomic<float> m_cursorX{-1.0f};
    std::atomic<float> m_cursorY{-1.0f};

    std::atomic<uint64_t> m_capturedFrameCount{0};
    std::atomic<uint64_t> m_presentedFrameCount{0};

    // High-precision timing
    uint32_t m_subframeIndex = 0;
    LARGE_INTEGER m_qpcFrequency{};
    LARGE_INTEGER m_lastCaptureTime{};
    LARGE_INTEGER m_lastPresentTime{};

    // CPU load profiling
    LARGE_INTEGER m_lastCpuQpc{};
    uint64_t m_lastCpuTime = 0;
};

} // namespace framegen

using FrameGenerator = framegen::FrameGenerator;
