#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <string>

class Window {
public:
    static bool SpawnWindow();
    static void DespawnWindow();

    static bool CreateDevice();
    static void DestroyDevice();

    static bool CreateImGui();
    static void DestroyImGui();

    static void StartRender();
    static void EndRender();

    static void SetClickthrough(HWND window, bool clickthrough);
    static void SetForeground(HWND window);

    static HWND hwnd;
    static bool isRunning;
    static bool isOpen;

    static ID3D11Device* device;
    static ID3D11DeviceContext* device_context;
    static IDXGISwapChain* swap_chain;
    static ID3D11RenderTargetView* render_targetview;

    static int screen_width;
    static int screen_height;

private:
    static WNDCLASSEX wc;
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
};
