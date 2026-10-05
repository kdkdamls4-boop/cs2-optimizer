#include "Window.hpp"
#include "Menu.hpp"
#include "framegen/FrameGenerator.hpp"

#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

HWND Window::hwnd = nullptr;
bool Window::isRunning = true;
bool Window::isOpen = false;

ID3D11Device* Window::device = nullptr;
ID3D11DeviceContext* Window::device_context = nullptr;
IDXGISwapChain* Window::swap_chain = nullptr;
ID3D11RenderTargetView* Window::render_targetview = nullptr;

int Window::screen_width = 1920;
int Window::screen_height = 1080;
WNDCLASSEX Window::wc = {};

bool Window::SpawnWindow() {
    ImGui_ImplWin32_EnableDpiAwareness();

    wc.cbSize = sizeof(wc);
    wc.style = 0;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = TEXT("CS2OptimizerOverlayClass");
    wc.lpfnWndProc = WndProc;

    RegisterClassEx(&wc);

    screen_width = GetSystemMetrics(SM_CXSCREEN);
    screen_height = GetSystemMetrics(SM_CYSCREEN);

    hwnd = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        wc.lpszClassName,
        TEXT("CS2 Optimizer Overlay"),
        WS_POPUP | WS_VISIBLE,
        0, 0, screen_width, screen_height,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    if (!hwnd)
        return false;

    if (!SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), BYTE(255), LWA_ALPHA))
        return false;

    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetClickthrough(hwnd, true);

    return true;
}

void Window::DespawnWindow() {
    framegen::FrameGenerator::Get().Shutdown();
    if (hwnd) {
        DestroyWindow(hwnd);
        hwnd = nullptr;
    }
    UnregisterClass(wc.lpszClassName, wc.hInstance);
}

bool Window::CreateDevice() {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

    HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0U,
        featureLevelArray, 2, D3D11_SDK_VERSION, &sd,
        &swap_chain, &device, &featureLevel, &device_context
    );

    if (result == DXGI_ERROR_UNSUPPORTED) {
        result = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0U,
            featureLevelArray, 2, D3D11_SDK_VERSION, &sd,
            &swap_chain, &device, &featureLevel, &device_context
        );
    }

    if (result != S_OK)
        return false;

    ID3D11Texture2D* back_buffer = nullptr;
    swap_chain->GetBuffer(0U, IID_PPV_ARGS(&back_buffer));
    if (back_buffer) {
        device->CreateRenderTargetView(back_buffer, nullptr, &render_targetview);
        back_buffer->Release();

        framegen::FrameGenerator::Get().Initialize(device, device_context, hwnd);
        return true;
    }

    return false;
}

void Window::DestroyDevice() {
    framegen::FrameGenerator::Get().Shutdown();
    if (render_targetview) { render_targetview->Release(); render_targetview = nullptr; }
    if (swap_chain) { swap_chain->Release(); swap_chain = nullptr; }
    if (device_context) { device_context->Release(); device_context = nullptr; }
    if (device) { device->Release(); device = nullptr; }
}

bool Window::CreateImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.IniFilename = nullptr; // Do not save .ini
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    if (!ImGui_ImplWin32_Init(hwnd))
        return false;

    if (!ImGui_ImplDX11_Init(device, device_context))
        return false;

    return true;
}

void Window::DestroyImGui() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

void Window::SetClickthrough(HWND window, bool clickthrough) {
    LONG_PTR style = GetWindowLongPtr(window, GWL_EXSTYLE);
    style |= WS_EX_LAYERED;
    if (clickthrough)
        style |= WS_EX_TRANSPARENT;
    else
        style &= ~WS_EX_TRANSPARENT;

    SetWindowLongPtr(window, GWL_EXSTYLE, style);
}

void Window::SetForeground(HWND window) {
    SetForegroundWindow(window);
}

void Window::StartRender() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        if (msg.message == WM_QUIT)
            isRunning = false;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void Window::EndRender() {
    ImGui::Render();

    // Clear with full transparency (0 alpha)
    float color[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
    device_context->OMSetRenderTargets(1, &render_targetview, nullptr);
    device_context->ClearRenderTargetView(render_targetview, color);

    auto& fg = framegen::FrameGenerator::Get();
    if (fg.IsEnabled()) {
        fg.ProcessAndRender(render_targetview, screen_width, screen_height);
    }

    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    // 60/144 Hz VSync when FrameGen is off, unthrottled (sync interval 0) when FrameGen is active!
    UINT sync_interval = fg.IsEnabled() ? 0U : 1U;
    swap_chain->Present(sync_interval, 0U);
}

LRESULT CALLBACK Window::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProc(hWnd, msg, wParam, lParam);
}
