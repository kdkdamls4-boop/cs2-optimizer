#include "FrameGenerator.hpp"
#include "FrameGenShader.h"

#include <d3dcompiler.h>
#include <d3d10.h>
#include <timeapi.h>
#include <iostream>
#include <chrono>
#include <algorithm>

#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "winmm.lib")

namespace framegen {

FrameGenerator& FrameGenerator::Get() {
    static FrameGenerator instance;
    return instance;
}

FrameGenerator::FrameGenerator() {
    QueryPerformanceFrequency(&m_qpcFrequency);
    m_baseFps.store(60.0f);
    m_genFps.store(120.0f);
    m_frametimeMs.store(8.33f);
    m_cpuUsagePercent.store(0.0f);
}

FrameGenerator::~FrameGenerator() {
    Shutdown();
}

bool FrameGenerator::Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext, HWND targetHwnd) {
    if (!pDevice || !pContext) {
        return false;
    }
    if (m_initialized) {
        return true;
    }

    m_pDevice = pDevice;
    m_pContext = pContext;
    m_targetHwnd = targetHwnd;

    // Direct3D 11 Multithread Safety: Enable multithread protection on the device
    ID3D10Multithread* pMultithread = nullptr;
    if (SUCCEEDED(pDevice->QueryInterface(__uuidof(ID3D10Multithread), reinterpret_cast<void**>(&pMultithread))) && pMultithread) {
        pMultithread->SetMultithreadProtected(TRUE);
        pMultithread->Release();
    }

    // Prevent recursive capture mirror loops: exclude overlay from desktop duplication
    // 0x00000011 = WDA_EXCLUDEFROMCAPTURE (Windows 10 build 19041+ / Windows 11)
    if (m_targetHwnd) {
        SetWindowDisplayAffinity(m_targetHwnd, 0x00000011);
    }

    QueryPerformanceFrequency(&m_qpcFrequency);
    QueryPerformanceCounter(&m_lastCaptureTime);
    QueryPerformanceCounter(&m_lastPresentTime);
    QueryPerformanceCounter(&m_lastCpuQpc);

    // Compile HLSL shaders and create constant buffer + sampler state
    if (!InitShaders()) {
        std::cerr << "[FrameGenerator] Critical error: failed to initialize HLSL shaders.\n";
        return false;
    }

    // Pre-allocate GPU VRAM texture ring buffers (1080x950 baseline)
    EnsureRingTextures(1920, 1080, DXGI_FORMAT_B8G8R8A8_UNORM);

    // Initialize DXGI 1.2 Desktop Duplication
    InitDuplication();

    // Spawn dedicated high-priority capture worker thread
    m_running.store(true);
    m_captureThread = std::thread(&FrameGenerator::CaptureWorkerThread, this);

    m_initialized = true;
    std::cout << "[FrameGenerator] Initialized: Desktop Duplication + Temporal HLSL Engine Ready.\n";
    return true;
}

void FrameGenerator::Shutdown() {
    m_running.store(false);
    if (m_captureThread.joinable()) {
        m_captureThread.join();
    }

    std::lock_guard<std::mutex> texLock(m_textureMutex);
    std::lock_guard<std::mutex> ctxLock(m_contextMutex);

    ReleaseRingTextures();
    ReleaseDuplication();

    if (m_samplerState) {
        m_samplerState->Release();
        m_samplerState = nullptr;
    }
    if (m_constantBuffer) {
        m_constantBuffer->Release();
        m_constantBuffer = nullptr;
    }
    if (m_pixelShader) {
        m_pixelShader->Release();
        m_pixelShader = nullptr;
    }
    if (m_vertexShader) {
        m_vertexShader->Release();
        m_vertexShader = nullptr;
    }

    m_pDevice = nullptr;
    m_pContext = nullptr;
    m_targetHwnd = nullptr;
    m_initialized = false;
    m_enabled.store(false);
}

void FrameGenerator::SetEnabled(bool enabled) {
    m_enabled.store(enabled);
    float base = m_baseFps.load();
    if (enabled) {
        float mul = (m_multiplier.load() == Multiplier::X3) ? 3.0f : 2.0f;
        m_genFps.store(base * mul);
        m_frametimeMs.store(1000.0f / (base * mul));
    } else {
        m_genFps.store(base);
        m_frametimeMs.store(1000.0f / base);
    }
}

bool FrameGenerator::IsEnabled() const {
    return m_enabled.load();
}

void FrameGenerator::SetMultiplier(Multiplier mul) {
    if (mul == Multiplier::X3) {
        m_multiplier.store(Multiplier::X3);
    } else {
        m_multiplier.store(Multiplier::X2);
    }

    if (m_enabled.load()) {
        float base = m_baseFps.load();
        float m = (m_multiplier.load() == Multiplier::X3) ? 3.0f : 2.0f;
        m_genFps.store(base * m);
        m_frametimeMs.store(1000.0f / (base * m));
    }
}

Multiplier FrameGenerator::GetMultiplier() const {
    return m_multiplier.load();
}

bool FrameGenerator::InitShaders() {
    if (!m_pDevice) return false;

    // 1. Compile Fullscreen Triangle Vertex Shader (vs_5_0)
    ID3DBlob* pVSBlob = nullptr;
    ID3DBlob* pErrorBlob = nullptr;
    HRESULT hr = D3DCompile(
        g_FrameGenShaderHLSL,
        strlen(g_FrameGenShaderHLSL),
        "FrameGenShader.hlsl",
        nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "VSMain",
        "vs_5_0",
        0,
        0,
        &pVSBlob,
        &pErrorBlob
    );

    if (FAILED(hr) || !pVSBlob) {
        if (pErrorBlob) {
            std::cerr << "[FrameGenerator] VS compilation failed: "
                      << static_cast<char*>(pErrorBlob->GetBufferPointer()) << "\n";
            pErrorBlob->Release();
        }
        return false;
    }

    hr = m_pDevice->CreateVertexShader(
        pVSBlob->GetBufferPointer(),
        pVSBlob->GetBufferSize(),
        nullptr,
        &m_vertexShader
    );
    pVSBlob->Release();
    if (FAILED(hr)) return false;

    // 2. Compile Temporal Motion Blending Pixel Shader (ps_5_0)
    ID3DBlob* pPSBlob = nullptr;
    hr = D3DCompile(
        g_FrameGenShaderHLSL,
        strlen(g_FrameGenShaderHLSL),
        "FrameGenShader.hlsl",
        nullptr,
        D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "PSMain",
        "ps_5_0",
        0,
        0,
        &pPSBlob,
        &pErrorBlob
    );

    if (FAILED(hr) || !pPSBlob) {
        if (pErrorBlob) {
            std::cerr << "[FrameGenerator] PS compilation failed: "
                      << static_cast<char*>(pErrorBlob->GetBufferPointer()) << "\n";
            pErrorBlob->Release();
        }
        return false;
    }

    hr = m_pDevice->CreatePixelShader(
        pPSBlob->GetBufferPointer(),
        pPSBlob->GetBufferSize(),
        nullptr,
        &m_pixelShader
    );
    pPSBlob->Release();
    if (FAILED(hr)) return false;

    // 3. Create Constant Buffer (48 bytes, 16-byte aligned)
    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(FrameGenConstants);
    cbDesc.Usage = D3D11_USAGE_DEFAULT;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = 0;
    hr = m_pDevice->CreateBuffer(&cbDesc, nullptr, &m_constantBuffer);
    if (FAILED(hr)) return false;

    // 4. Create Linear Clamp Sampler State
    D3D11_SAMPLER_DESC sampDesc{};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampDesc.MinLOD = 0;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    hr = m_pDevice->CreateSamplerState(&sampDesc, &m_samplerState);
    if (FAILED(hr)) return false;

    return true;
}

bool FrameGenerator::InitDuplication() {
    if (!m_pDevice) return false;
    ReleaseDuplication();

    IDXGIDevice* pDXGIDevice = nullptr;
    HRESULT hr = m_pDevice->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&pDXGIDevice));
    if (FAILED(hr) || !pDXGIDevice) return false;

    IDXGIAdapter* pAdapter = nullptr;
    hr = pDXGIDevice->GetAdapter(&pAdapter);
    pDXGIDevice->Release();
    if (FAILED(hr) || !pAdapter) return false;

    IDXGIOutput* pOutput = nullptr;
    hr = pAdapter->EnumOutputs(0, &pOutput);
    pAdapter->Release();
    if (FAILED(hr) || !pOutput) return false;

    IDXGIOutput1* pOutput1 = nullptr;
    hr = pOutput->QueryInterface(__uuidof(IDXGIOutput1), reinterpret_cast<void**>(&pOutput1));
    pOutput->Release();
    if (FAILED(hr) || !pOutput1) return false;

    hr = pOutput1->DuplicateOutput(m_pDevice, &m_duplication);
    pOutput1->Release();
    return SUCCEEDED(hr);
}

void FrameGenerator::ReleaseDuplication() {
    if (m_duplication) {
        m_duplication->Release();
        m_duplication = nullptr;
    }
}

bool FrameGenerator::EnsureRingTextures(uint32_t width, uint32_t height, DXGI_FORMAT format) {
    if (width == 0 || height == 0 || !m_pDevice) return false;
    if (m_ringTextures[0] && m_ringTextures[1] &&
        m_texWidth == width && m_texHeight == height && m_texFormat == format) {
        return true;
    }

    ReleaseRingTextures();

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = 1;

    for (int i = 0; i < 2; ++i) {
        HRESULT hr = m_pDevice->CreateTexture2D(&desc, nullptr, &m_ringTextures[i]);
        if (FAILED(hr)) {
            ReleaseRingTextures();
            return false;
        }
        hr = m_pDevice->CreateShaderResourceView(m_ringTextures[i], &srvDesc, &m_ringSRVs[i]);
        if (FAILED(hr)) {
            ReleaseRingTextures();
            return false;
        }
    }

    m_texWidth = width;
    m_texHeight = height;
    m_texFormat = format;
    return true;
}

void FrameGenerator::ReleaseRingTextures() {
    for (int i = 0; i < 2; ++i) {
        if (m_ringSRVs[i]) {
            m_ringSRVs[i]->Release();
            m_ringSRVs[i] = nullptr;
        }
        if (m_ringTextures[i]) {
            m_ringTextures[i]->Release();
            m_ringTextures[i] = nullptr;
        }
    }
    m_texWidth = 0;
    m_texHeight = 0;
}

void FrameGenerator::CaptureWorkerThread() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    timeBeginPeriod(1);

    while (m_running.load()) {
        if (!m_enabled.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            UpdateCpuUsageTelemetry();
            continue;
        }

        if (!m_duplication) {
            if (!InitDuplication()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
        }

        DXGI_OUTDUPL_FRAME_INFO frameInfo{};
        IDXGIResource* pDesktopResource = nullptr;
        HRESULT hr = m_duplication->AcquireNextFrame(16, &frameInfo, &pDesktopResource);

        if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            UpdateCpuUsageTelemetry();
            continue;
        }

        if (hr == DXGI_ERROR_ACCESS_LOST) {
            ReleaseDuplication();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        if (SUCCEEDED(hr) && pDesktopResource) {
            ID3D11Texture2D* pAcquiredTexture = nullptr;
            hr = pDesktopResource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&pAcquiredTexture));
            if (SUCCEEDED(hr) && pAcquiredTexture) {
                D3D11_TEXTURE2D_DESC desc{};
                pAcquiredTexture->GetDesc(&desc);

                // Track cursor coordinates for shader anti-ghosting exclusion
                if (frameInfo.PointerPosition.Visible) {
                    m_cursorX.store(static_cast<float>(frameInfo.PointerPosition.Position.x));
                    m_cursorY.store(static_cast<float>(frameInfo.PointerPosition.Position.y));
                } else {
                    POINT pt{};
                    if (GetCursorPos(&pt) && m_targetHwnd) {
                        ScreenToClient(m_targetHwnd, &pt);
                        m_cursorX.store(static_cast<float>(pt.x));
                        m_cursorY.store(static_cast<float>(pt.y));
                    }
                }

                // Advance GPU VRAM ring buffer without CPU memcpy
                {
                    std::lock_guard<std::mutex> texLock(m_textureMutex);
                    EnsureRingTextures(desc.Width, desc.Height, desc.Format);

                    if (m_ringTextures[0] && m_ringTextures[1]) {
                        std::lock_guard<std::mutex> ctxLock(m_contextMutex);
                        int nextIndex = 1 - m_currIndex;
                        m_pContext->CopyResource(m_ringTextures[nextIndex], pAcquiredTexture);
                        m_currIndex = nextIndex;
                        m_capturedFrameCount.fetch_add(1);
                    }
                }

                pAcquiredTexture->Release();
            }

            pDesktopResource->Release();
            m_duplication->ReleaseFrame();

            UpdateBaseFpsTelemetry();
            UpdateCpuUsageTelemetry();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    timeEndPeriod(1);
}

void FrameGenerator::ProcessAndRender(ID3D11RenderTargetView* pRTV, int screenWidth, int screenHeight) {
    if (!m_initialized || !m_enabled.load()) {
        return;
    }
    if (!pRTV || !m_pDevice || !m_pContext || screenWidth <= 0 || screenHeight <= 0) {
        return;
    }

    std::lock_guard<std::mutex> texLock(m_textureMutex);
    std::lock_guard<std::mutex> ctxLock(m_contextMutex);

    if (!m_ringTextures[0] || !m_ringTextures[1] || !m_ringSRVs[0] || !m_ringSRVs[1]) {
        EnsureRingTextures(screenWidth, screenHeight, DXGI_FORMAT_B8G8R8A8_UNORM);
        if (!m_ringTextures[0] || !m_ringTextures[1]) {
            return;
        }
    }

    // Temporal subframe pacing: determine interpolation point t
    Multiplier mul = m_multiplier.load();
    float t = 0.5f;

    if (mul == Multiplier::X3) {
        m_subframeIndex = (m_subframeIndex + 1) % 3;
        if (m_subframeIndex == 0) {
            t = 0.0f; // Base frame F_{t-1}
        } else if (m_subframeIndex == 1) {
            t = 1.0f / 3.0f; // 0.3333f subframe
        } else {
            t = 2.0f / 3.0f; // 0.6667f subframe
        }
    } else { // Multiplier::X2
        m_subframeIndex = (m_subframeIndex + 1) % 2;
        if (m_subframeIndex == 0) {
            t = 0.0f; // Base frame F_{t-1}
        } else {
            t = 0.5f; // Midpoint interpolated frame
        }
    }

    // Populate constant buffer
    FrameGenConstants cb{};
    cb.resolution[0] = static_cast<float>(screenWidth);
    cb.resolution[1] = static_cast<float>(screenHeight);
    cb.invResolution[0] = 1.0f / static_cast<float>(screenWidth);
    cb.invResolution[1] = 1.0f / static_cast<float>(screenHeight);
    cb.interpolationFactor = t;
    cb.motionSensitivity = 0.08f;

    POINT pt{};
    if (GetCursorPos(&pt) && m_targetHwnd) {
        ScreenToClient(m_targetHwnd, &pt);
        cb.cursorPos[0] = static_cast<float>(pt.x);
        cb.cursorPos[1] = static_cast<float>(pt.y);
    } else {
        cb.cursorPos[0] = m_cursorX.load();
        cb.cursorPos[1] = m_cursorY.load();
    }
    cb.cursorRadius = 24.0f;
    cb.pad[0] = 0.0f;
    cb.pad[1] = 0.0f;
    cb.pad[2] = 0.0f;

    m_pContext->UpdateSubresource(m_constantBuffer, 0, nullptr, &cb, 0, 0);

    // Set viewport
    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(screenWidth);
    vp.Height = static_cast<float>(screenHeight);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0.0f;
    vp.TopLeftY = 0.0f;
    m_pContext->RSSetViewports(1, &vp);

    // Set render target
    m_pContext->OMSetRenderTargets(1, &pRTV, nullptr);

    // Bind dual-frame textures and shaders
    int prevIdx = 1 - m_currIndex;
    int currIdx = m_currIndex;
    ID3D11ShaderResourceView* srvs[2] = { m_ringSRVs[prevIdx], m_ringSRVs[currIdx] };

    m_pContext->IASetInputLayout(nullptr);
    m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_pContext->VSSetShader(m_vertexShader, nullptr, 0);
    m_pContext->PSSetShader(m_pixelShader, nullptr, 0);
    m_pContext->PSSetConstantBuffers(0, 1, &m_constantBuffer);
    m_pContext->PSSetShaderResources(0, 2, srvs);
    m_pContext->PSSetSamplers(0, 1, &m_samplerState);

    // Draw full-screen triangle
    m_pContext->Draw(3, 0);

    // Unbind shader resources to prevent D3D11 resource hazards
    ID3D11ShaderResourceView* nullSRVs[2] = { nullptr, nullptr };
    m_pContext->PSSetShaderResources(0, 2, nullSRVs);
    ID3D11Buffer* nullCB = nullptr;
    m_pContext->PSSetConstantBuffers(0, 1, &nullCB);

    m_presentedFrameCount.fetch_add(1);

    // Update real-time presentation cadence telemetry
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (m_lastPresentTime.QuadPart > 0 && m_qpcFrequency.QuadPart > 0) {
        double deltaSec = static_cast<double>(now.QuadPart - m_lastPresentTime.QuadPart) /
                          static_cast<double>(m_qpcFrequency.QuadPart);
        if (deltaSec > 0.0001 && deltaSec < 0.5) {
            float instantFps = static_cast<float>(1.0 / deltaSec);
            float currGen = m_genFps.load();
            float smoothed = 0.90f * currGen + 0.10f * instantFps;
            m_genFps.store(smoothed);
            m_frametimeMs.store(1000.0f / smoothed);
        }
    }
    m_lastPresentTime = now;
}

void FrameGenerator::UpdateBaseFpsTelemetry() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (m_lastCaptureTime.QuadPart > 0 && m_qpcFrequency.QuadPart > 0) {
        double deltaSec = static_cast<double>(now.QuadPart - m_lastCaptureTime.QuadPart) /
                          static_cast<double>(m_qpcFrequency.QuadPart);
        if (deltaSec > 0.001 && deltaSec < 0.5) {
            float instantBaseFps = static_cast<float>(1.0 / deltaSec);
            float currBase = m_baseFps.load();
            float smoothed = 0.90f * currBase + 0.10f * instantBaseFps;
            m_baseFps.store(smoothed);

            float mul = (m_multiplier.load() == Multiplier::X3) ? 3.0f : 2.0f;
            float gen = m_enabled.load() ? (smoothed * mul) : smoothed;
            m_genFps.store(gen);
            m_frametimeMs.store((gen > 0.001f) ? (1000.0f / gen) : 16.67f);
        }
    }
    m_lastCaptureTime = now;
}

void FrameGenerator::UpdateCpuUsageTelemetry() {
    FILETIME ftCreation{}, ftExit{}, ftKernel{}, ftUser{};
    if (GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser)) {
        ULARGE_INTEGER k, u;
        k.LowPart = ftKernel.dwLowDateTime;
        k.HighPart = ftKernel.dwHighDateTime;
        u.LowPart = ftUser.dwLowDateTime;
        u.HighPart = ftUser.dwHighDateTime;
        uint64_t totalProcTime = k.QuadPart + u.QuadPart;

        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        if (m_lastCpuTime > 0 && m_lastCpuQpc.QuadPart > 0 && m_qpcFrequency.QuadPart > 0) {
            double elapsedSec = static_cast<double>(now.QuadPart - m_lastCpuQpc.QuadPart) /
                                static_cast<double>(m_qpcFrequency.QuadPart);
            if (elapsedSec >= 0.5) {
                uint64_t deltaProc100ns = totalProcTime - m_lastCpuTime;
                double procSec = static_cast<double>(deltaProc100ns) / 10000000.0;

                SYSTEM_INFO sysInfo{};
                GetSystemInfo(&sysInfo);
                DWORD numCores = sysInfo.dwNumberOfProcessors ? sysInfo.dwNumberOfProcessors : 1;

                double cpuPercent = (procSec / (elapsedSec * numCores)) * 100.0;
                if (cpuPercent < 0.0) cpuPercent = 0.0;
                m_cpuUsagePercent.store(static_cast<float>(cpuPercent));

                m_lastCpuTime = totalProcTime;
                m_lastCpuQpc = now;
            }
        } else {
            m_lastCpuTime = totalProcTime;
            m_lastCpuQpc = now;
        }
    }
}

float FrameGenerator::GetBaseFPS() const {
    return m_baseFps.load();
}

float FrameGenerator::GetGeneratedFPS() const {
    if (!m_enabled.load()) {
        return m_baseFps.load();
    }
    return m_genFps.load();
}

float FrameGenerator::GetFrametimeMs() const {
    return m_frametimeMs.load();
}

float FrameGenerator::GetCpuUsagePercent() const {
    return m_cpuUsagePercent.load();
}

} // namespace framegen
