#pragma once

#include <string>

enum class Tab {
    QUICK_BOOST,
    CONFIG,
    NETWORK,
    WINDOWS,
    CLEANER,
    LATENCY,
    SAFETY
};

class Menu {
public:
    static bool Init();
    static void Render();
    static void RenderHUD();
    static void RenderStartupHelp();

    static Tab active_tab;
    static std::string status_banner;
    static bool is_status_error;
    static bool show_hud;

private:
    static void SetupStyles();
    static void RenderQuickBoost();
    static void RenderConfig();
    static void RenderNetwork();
    static void RenderWindows();
    static void RenderCleaner();
    static void RenderLatency();
    static void RenderSafety();
};
