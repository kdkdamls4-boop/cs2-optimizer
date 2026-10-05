#include "Menu.hpp"
#include "Window.hpp"
#include "core/Optimizer.hpp"
#include "core/NetworkOptimizer.hpp"
#include "core/WindowsTweaks.hpp"
#include "framegen/FrameGenerator.hpp"
#include "assets/fonts/Icons.h"

#include <imgui.h>
#include <shellapi.h>
#include <iostream>

Tab Menu::active_tab = Tab::QUICK_BOOST;
std::string Menu::status_banner = "Готов к работе. Нажмите [1-Click Boost] или выберите опцию.";
bool Menu::is_status_error = false;
bool Menu::show_hud = true;

bool Menu::Init() {
    SetupStyles();
    return true;
}

void Menu::SetupStyles() {
    ImGuiStyle& style = ImGui::GetStyle();

    style.Colors[ImGuiCol_Text]                  = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_TextDisabled]          = ImVec4(0.55f, 0.58f, 0.62f, 1.00f);
    style.Colors[ImGuiCol_WindowBg]              = ImColor(12, 13, 16, 245);
    style.Colors[ImGuiCol_ChildBg]               = ImColor(16, 18, 22, 255);
    style.Colors[ImGuiCol_PopupBg]               = ImColor(16, 18, 22, 250);
    style.Colors[ImGuiCol_Border]                = ImColor(45, 50, 60, 200);
    style.Colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    style.Colors[ImGuiCol_FrameBg]               = ImColor(24, 27, 34);
    style.Colors[ImGuiCol_FrameBgHovered]        = ImColor(32, 38, 48);
    style.Colors[ImGuiCol_FrameBgActive]         = ImColor(40, 48, 62);
    style.Colors[ImGuiCol_TitleBg]               = ImColor(10, 11, 14);
    style.Colors[ImGuiCol_TitleBgActive]         = ImColor(12, 14, 18);
    style.Colors[ImGuiCol_TitleBgCollapsed]      = ImColor(8, 9, 11);
    style.Colors[ImGuiCol_MenuBarBg]             = ImColor(16, 18, 22);
    style.Colors[ImGuiCol_ScrollbarBg]           = ImColor(10, 11, 14);
    style.Colors[ImGuiCol_ScrollbarGrab]         = ImColor(40, 45, 55);
    style.Colors[ImGuiCol_ScrollbarGrabHovered]  = ImColor(50, 58, 70);
    style.Colors[ImGuiCol_ScrollbarGrabActive]   = ImColor(0, 140, 220);
    style.Colors[ImGuiCol_CheckMark]             = ImVec4(0.00f, 0.70f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_SliderGrab]            = ImVec4(0.00f, 0.60f, 0.90f, 1.00f);
    style.Colors[ImGuiCol_SliderGrabActive]      = ImVec4(0.00f, 0.75f, 1.00f, 1.00f);
    style.Colors[ImGuiCol_Button]                = ImColor(26, 30, 38);
    style.Colors[ImGuiCol_ButtonHovered]         = ImVec4(0.00f, 0.55f, 0.85f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive]          = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);
    style.Colors[ImGuiCol_Header]                = ImColor(28, 34, 44);
    style.Colors[ImGuiCol_HeaderHovered]         = ImVec4(0.00f, 0.55f, 0.85f, 0.80f);
    style.Colors[ImGuiCol_HeaderActive]          = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);
    style.Colors[ImGuiCol_Separator]             = ImColor(45, 50, 60);
    style.Colors[ImGuiCol_SeparatorHovered]      = ImVec4(0.00f, 0.55f, 0.85f, 0.80f);
    style.Colors[ImGuiCol_SeparatorActive]       = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);
    style.Colors[ImGuiCol_Tab]                   = ImColor(20, 24, 30);
    style.Colors[ImGuiCol_TabHovered]            = ImVec4(0.00f, 0.55f, 0.85f, 0.80f);
    style.Colors[ImGuiCol_TabActive]             = ImVec4(0.00f, 0.45f, 0.75f, 1.00f);

    style.WindowRounding    = 10.0f;
    style.ChildRounding     = 8.0f;
    style.FrameRounding     = 5.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 5.0f;

    style.WindowPadding     = ImVec2(12.0f, 12.0f);
    style.FramePadding      = ImVec2(8.0f, 5.0f);
    style.ItemSpacing       = ImVec2(8.0f, 7.0f);

    auto& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontConfig font_cfg;
    font_cfg.OversampleH = 2;
    font_cfg.OversampleV = 2;
    io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.0f, &font_cfg, io.Fonts->GetGlyphRangesCyrillic());
    io.Fonts->Build();
}

void Menu::RenderStartupHelp() {
    static bool has_opened_menu = false;
    if (has_opened_menu)
        return;

    if (Window::isOpen) {
        has_opened_menu = true;
        return;
    }

    auto& io = ImGui::GetIO();
    auto screen = io.DisplaySize;
    auto d = ImGui::GetBackgroundDrawList();

    const char* help = "[ CS2 OPTIMIZER ] Press [RIGHT SHIFT] or [INSERT] to open the menu | Press [END] to exit";
    auto size = ImGui::CalcTextSize(help);

    // Draw dark rounded banner in top center of screen
    ImVec2 pMin(screen.x / 2 - size.x / 2 - 16, 25);
    ImVec2 pMax(screen.x / 2 + size.x / 2 + 16, 25 + size.y + 14);

    d->AddRectFilled(pMin, pMax, IM_COL32(10, 12, 16, 220), 8.0f);
    d->AddRect(pMin, pMax, IM_COL32(0, 140, 220, 200), 8.0f, 0, 1.5f);

    d->AddText(
        ImVec2(screen.x / 2 - size.x / 2, 32),
        IM_COL32(230, 245, 255, 255),
        help
    );
}

void Menu::Render() {
    if (!Window::isOpen)
        return;

    auto& io = ImGui::GetIO();
    auto screen = io.DisplaySize;
    if (screen.x <= 0 || screen.y <= 0)
        return;

    ImGui::SetNextWindowSize(ImVec2(720, 470), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(screen.x / 2 - 360, screen.y / 2 - 235), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("CS2 Performance Optimizer | Faceit & VAC Safe", &Window::isOpen, ImGuiWindowFlags_NoCollapse)) {
        auto avail = ImGui::GetContentRegionAvail();

        // Hardware Profile Top Banner
        auto& opt = Optimizer::Get();
        const auto& hw = opt.GetHardwareInfo();

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImColor(10, 12, 15, 220).Value);
        ImGui::BeginChild("##hw_header", ImVec2(0, 36), true);
        {
            ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "ПК:");
            ImGui::SameLine();
            ImGui::Text("%s | %s | %llu MB | %s",
                hw.cpu_name.c_str(), hw.gpu_name.c_str(), hw.total_ram_mb,
                hw.hardware_tier.c_str());
            ImGui::SameLine(ImGui::GetWindowWidth() - 190);
            ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[*] Faceit & VAC Safe");
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::Spacing();

        // Main Layout: Left Tabs + Right Content
        float content_height = ImGui::GetContentRegionAvail().y - 34; // leave space for status footer

        // Left Navigation Bar (matching cs2-external style)
        ImGui::BeginChild("##tab_buttons", ImVec2(170, content_height), true);
        {
            auto TabBtn = [](const char* label, Tab tab) {
                bool is_active = (active_tab == tab);
                if (is_active) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.45f, 0.75f, 1.00f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.55f, 0.85f, 1.00f));
                }
                if (ImGui::Button(label, ImVec2(-1, 30))) {
                    active_tab = tab;
                }
                if (is_active) {
                    ImGui::PopStyleColor(2);
                }
            };

            TabBtn("Быстрый Буст", Tab::QUICK_BOOST);
            TabBtn("Конфиг CS2", Tab::CONFIG);
            TabBtn("Сеть / Sub-Tick", Tab::NETWORK);
            TabBtn("Твики Windows", Tab::WINDOWS);
            TabBtn("Очистка кэша", Tab::CLEANER);
            TabBtn("Таймер / CPU", Tab::LATENCY);
            TabBtn("Безопасность", Tab::SAFETY);
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // Right Content Area
        ImGui::BeginChild("##tab_content", ImVec2(0, content_height), true);
        {
            switch (active_tab) {
            case Tab::QUICK_BOOST:
                RenderQuickBoost();
                break;
            case Tab::CONFIG:
                RenderConfig();
                break;
            case Tab::NETWORK:
                RenderNetwork();
                break;
            case Tab::WINDOWS:
                RenderWindows();
                break;
            case Tab::CLEANER:
                RenderCleaner();
                break;
            case Tab::LATENCY:
                RenderLatency();
                break;
            case Tab::SAFETY:
                RenderSafety();
                break;
            }
        }
        ImGui::EndChild();

        // Footer Status Bar
        ImVec4 col = is_status_error ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f) : ImVec4(0.3f, 0.95f, 0.4f, 1.0f);
        ImGui::TextColored(col, "[Статус]: %s", status_banner.c_str());
        ImGui::SameLine(ImGui::GetWindowWidth() - 210);
        ImGui::TextDisabled("[RIGHT SHIFT] - скрыть");
    }
    ImGui::End();
}

void Menu::RenderQuickBoost() {
    auto& opt = Optimizer::Get();

    const auto& hw = opt.GetHardwareInfo();
    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Готовые профили оптимизации в 1 клик:");

    // Profile 1: Tournament / Esports (Zero Latency)
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.45f, 0.75f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.10f, 0.55f, 0.90f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.38f, 0.65f, 1.00f));
    if (ImGui::Button("Турнир / Киберспорт (Zero Latency)", ImVec2(280, 38))) {
        is_status_error = !opt.ApplyTournamentProfile(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("1280x960, чистые текстуры, Frame Gen ВЫКЛ, Sub-tick + Steam Audio CFG, High Priority + P-cores/CCD0, 0.5ms таймер");
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();

    // Profile 2: Extreme FPS (Potato Boost)
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.35f, 0.05f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.45f, 0.10f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.30f, 0.00f, 1.00f));
    if (ImGui::Button("Экстремальный FPS (Potato Boost)", ImVec2(270, 38))) {
        is_status_error = !opt.ApplyExtremePotatoProfile(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("1080x950, Extreme LOD (пластилин), FSR, Frame Gen x2 ВКЛ, Sub-tick + Audio CFG, High Priority, очистка RAM");
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();

    // 1-Click Restore / Сброс в дефолт
    ImGui::PushStyleColor(ImGuiCol_Button, ImColor(45, 25, 25).Value);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImColor(65, 32, 32).Value);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImColor(35, 18, 18).Value);
    if (ImGui::Button("1-Click Restore / Сброс в дефолт", ImVec2(245, 38))) {
        is_status_error = !opt.RestoreAllSystemDefaults(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Сброс всех твиков реестра, схем питания, видео-настроек, CFG и таймеров к системным дефолтам");
    }
    ImGui::PopStyleColor(3);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.32f, 0.48f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.42f, 0.60f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.08f, 0.25f, 0.40f, 1.00f));
    if (ImGui::Button("   ПРИМЕНИТЬ ПОЛНЫЙ БУСТ CS2 (Universal 1-Click Boost)   ", ImVec2(-1, 32))) {
        is_status_error = !opt.PerformFullBoost(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::PopStyleColor(3);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Dedicated Controls
    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Экстремальная графика & Генерация кадров:");

    // 1. Extreme LOD (Potato textures)
    bool lod_active = opt.IsExtremeLODActive();
    if (ImGui::Checkbox("Экстремальный LOD (Пластилиновые текстуры)", &lod_active)) {
        is_status_error = !opt.SetExtremeLOD(lod_active, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Форсирует ультра-низкие мип-мапы текстур (Potato textures) без модификации .vpk (100%% sv_pure 1 safe)");
    }

    // 2. Frame Generation (Frame Gen x2 / x3)
    auto& fg = framegen::FrameGenerator::Get();
    bool fg_active = fg.IsEnabled();
    if (ImGui::Checkbox("Генерация кадров (Frame Gen x2)", &fg_active)) {
        fg.SetEnabled(fg_active);
        status_banner = fg_active ? "Генерация кадров (Frame Gen) активирована." : "Генерация кадров отключена.";
        is_status_error = false;
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Аппаратная интерполяция кадров через DXGI оверлей (60 -> 120+ FPS)");
    }

    ImGui::SameLine();
    ImGui::TextDisabled("| Множитель:");
    ImGui::SameLine();
    bool is_x2 = (fg.GetMultiplier() == framegen::Multiplier::X2);
    bool is_x3 = (fg.GetMultiplier() == framegen::Multiplier::X3);
    if (ImGui::RadioButton("x2", is_x2)) {
        fg.SetMultiplier(framegen::Multiplier::X2);
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("x3", is_x3)) {
        fg.SetMultiplier(framegen::Multiplier::X3);
    }

    ImGui::Spacing();

    // 3. Adaptive Resolution Presets
    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Адаптивное разрешение экрана (cs2_video.txt):");

    char nativeBtn[64];
    snprintf(nativeBtn, sizeof(nativeBtn), "Родное (%ux%u)", hw.screen_width > 0 ? hw.screen_width : 1920, hw.screen_height > 0 ? hw.screen_height : 1080);
    if (ImGui::Button(nativeBtn, ImVec2(150, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::NATIVE, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Сохраняет родное разрешение монитора, но выключает HDR (-1), тени и MSAA");

    ImGui::SameLine();
    if (ImGui::Button("Киберспорт 4:3 (1280x960)", ImVec2(200, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::COMPETITIVE_4_3, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Классика турниров CS2: широкие модельки, минимальный инпут-лаг и стабильный FPS");

    ImGui::SameLine();
    if (ImGui::Button("Экстремальный 1080x950", ImVec2(175, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::EXTREME_BOOST, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Сжатое кастомное разрешение (-50.5%% пикселей) для максимального буста на встройках");

    ImGui::SameLine();

    // 4. Restore Defaults
    ImGui::PushStyleColor(ImGuiCol_Button, ImColor(38, 26, 26).Value);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImColor(56, 32, 32).Value);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImColor(30, 20, 20).Value);
    if (ImGui::Button("Вернуть на дефолт", ImVec2(180, 32))) {
        is_status_error = !opt.RestoreDefaultConfig(status_banner);
        if (!is_status_error) {
            opt.CopyToClipboard(opt.GetDefaultLaunchOptions());
            status_banner += " Параметры (-novid) скопированы.";
        }
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::PopStyleColor(3);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Откатывает cs2_video.txt из бэкапа и восстанавливает стандартные параметры");
    }

    ImGui::Spacing();
    ImGui::Checkbox("Отображать счетчик FPS / Frametime (HUD)", &show_hud);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Prominent notice about applying in running game
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImColor(22, 26, 34, 220).Value);
    ImGui::BeginChild("##quick_notice", ImVec2(0, 56), true);
    {
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "[!] ВНИМАНИЕ: Как применить буст в игре:");
        ImGui::TextWrapped("Если CS2 уже была открыта: введите в консоли игры (~): exec cs2_fps_boost.cfg");
        ImGui::TextWrapped("Или перезапустите CS2 с параметрами запуска из буфера обмена!");
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.7f, 0.8f, 0.9f, 1.0f), "Что включено в буст:");
    ImGui::BulletText("Синхронизация sub-tick: engine_low_latency_sleep_after_client_tick true");
    ImGui::BulletText("Устранение просадок при спрее: отключение дыма от пуль своего оружия");
    ImGui::BulletText("Твик под Intel Iris Xe (Alder Lake GT2): отключение динамического света");
    ImGui::BulletText("Высокоточный 1.0ms таймер Windows (минимальный инпут лаг мыши)");
    ImGui::BulletText("Очистка Standby RAM перед запуском CS2");
}

void Menu::RenderConfig() {
    auto& opt = Optimizer::Get();
    std::string cfgDir = opt.FindCs2CfgPath();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Управление файлами конфигурации CS2:");
    ImGui::TextWrapped("Генерация низколатентного конфига cs2_fps_boost.cfg с автозапуском через autoexec.cfg.");

    ImGui::Spacing();

    if (!cfgDir.empty()) {
        ImGui::TextDisabled("Путь: %s", cfgDir.c_str());
        if (ImGui::Button("Открыть папку CFG в Проводнике", ImVec2(280, 26))) {
            ShellExecuteA(nullptr, "open", cfgDir.c_str(), nullptr, nullptr, SW_SHOWDEFAULT);
        }
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Папка игры не найдена. Убедитесь, что CS2 установлена в Steam.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Button("Установить Boost CFG", ImVec2(220, 30))) {
        is_status_error = !opt.InstallBoostConfig(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Удалить CFG (Вернуть Дефолт)", ImVec2(240, 30))) {
        is_status_error = !opt.RestoreDefaultConfig(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Параметры запуска Steam (Универсальные & Адаптивные):");

    static bool include_smart_threads = false;
    std::string launchOpts = opt.GetAdaptiveLaunchOptions(include_smart_threads);
    static char launchBuf[256];
    strncpy_s(launchBuf, launchOpts.c_str(), sizeof(launchBuf));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##launch_opts", launchBuf, sizeof(launchBuf), ImGuiInputTextFlags_ReadOnly);

    if (ImGui::Button("Скопировать параметры в буфер", ImVec2(250, 28))) {
        if (opt.CopyToClipboard(launchOpts)) {
            status_banner = "Параметры запуска скопированы в буфер обмена!";
            is_status_error = false;
        } else {
            status_banner = "Ошибка копирования.";
            is_status_error = true;
        }
        std::cout << "[CMD] " << status_banner << " (" << launchOpts << ")\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Скопировать дефолтные (-novid)", ImVec2(220, 28))) {
        opt.CopyToClipboard(opt.GetDefaultLaunchOptions());
        status_banner = "Дефолтные параметры (-novid) скопированы.";
        is_status_error = false;
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    const auto& hw = opt.GetHardwareInfo();
    ImGui::Checkbox("Включить адаптивный расчет потоков (-threads)", &include_smart_threads);
    if (include_smart_threads) {
        if (hw.is_amd_ryzen) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f),
                "[!] Обнаружен AMD Ryzen: разработчики рекомендуют играть БЕЗ -threads (для эффективного 3D V-Cache / CCX).");
        } else if (hw.is_intel_hybrid) {
            ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f),
                "[*] Обнаружен Intel Hybrid: рассчитано -threads %u (привязка Source 2 к мощным P-ядрам).", opt.GetOptimalThreadCount());
        } else {
            ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f),
                "[*] Стандартный CPU: подобрано -threads %u (%u потоков).", opt.GetOptimalThreadCount(), hw.logical_threads);
        }
    } else {
        ImGui::TextDisabled("По умолчанию используется универсальная строка без -threads (100%% безопасность для любого ПК).");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Оптимизация видео-настроек CS2 (cs2_video.txt):");
    ImGui::TextWrapped("Отключает тяжелое сглаживание 4x/8x MSAA, динамические тени и затемнение (Ambient Occlusion) напрямую в файле настроек CS2 (+40-80 FPS).");

    ImGui::Spacing();
    char nativeCfgBtn[64];
    snprintf(nativeCfgBtn, sizeof(nativeCfgBtn), "Родное (%ux%u)", hw.screen_width > 0 ? hw.screen_width : 1920, hw.screen_height > 0 ? hw.screen_height : 1080);
    if (ImGui::Button(nativeCfgBtn, ImVec2(150, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::NATIVE, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Киберспорт 4:3 (1280x960)", ImVec2(200, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::COMPETITIVE_4_3, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Экстремальный 1080x950", ImVec2(175, 30))) {
        is_status_error = !opt.ApplyResolutionPreset(ResolutionPreset::EXTREME_BOOST, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    bool lod_cfg_active = opt.IsExtremeLODActive();
    if (ImGui::Checkbox("Экстремальный LOD##cfg", &lod_cfg_active)) {
        is_status_error = !opt.SetExtremeLOD(lod_cfg_active, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    if (ImGui::Button("Оптимизировать графику CS2 (Отключить MSAA/тени)", ImVec2(370, 30))) {
        is_status_error = !opt.OptimizeVideoSettings(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Вернуть графику из бэкапа", ImVec2(200, 30))) {
        is_status_error = !opt.RestoreVideoSettings(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Генератор параметров Sub-Tick & Steam Audio (CFG):");
    if (ImGui::Button("Применить Sub-Tick сетевой CFG (buffer 0, rate 1M)", ImVec2(360, 28))) {
        is_status_error = !opt.GenerateSubTickCfg(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Оптимизировать Steam Audio (0% HRTF CPU)", ImVec2(310, 28))) {
        is_status_error = !opt.ApplySteamAudioOptimizations(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
}

void Menu::RenderNetwork() {
    auto& opt = Optimizer::Get();
    auto& net = opt.GetNetworkOptimizer();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Оптимизация сетевого стека Sub-Tick (Низкая задержка пакетов):");
    ImGui::TextWrapped("Windows по умолчанию задерживает мелкие сетевые пакеты (алгоритм Нейгла) и троттлит сетевой ввод-вывод при воспроизведении мультимедиа (MMCSS). Данные твики гарантируют мгновенную отправку саб-тик тиков CS2.");

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 1. Nagle Algorithm
    bool nagleDisabled = net.IsNagleDisabled();
    if (nagleDisabled) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[ОТКЛЮЧЕН] Алгоритм Нейгла (TcpAckFrequency = 1, TCPNoDelay = 1, DelAckTicks = 0)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[СТАНДАРТ] Алгоритм Нейгла активен (возможна задержка отправки пакетов до 200 мс)");
    }

    if (ImGui::Button("Отключить алгоритм Нейгла (TCPNoDelay / AckFreq=1)", ImVec2(400, 30))) {
        is_status_error = !net.DisableNagleAlgorithm(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Убирает задержку сборки пакетов на всех активных сетевых адаптерах в реестре HKLM.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 2. MMCSS Network Throttling
    bool mmcssRemoved = net.IsMmcSSThrottlingRemoved();
    if (mmcssRemoved) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[ОТКЛЮЧЕН] Сетевой троттлинг MMCSS (NetworkThrottlingIndex = 0xFFFFFFFF, SystemResponsiveness = 0)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[СТАНДАРТ] Сетевой троттлинг MMCSS активен (ограничение до 10 пакетов/мс)");
    }

    if (ImGui::Button("Снять сетевой троттлинг MMCSS (0xFFFFFFFF & SystemResponsiveness=0)", ImVec2(460, 30))) {
        is_status_error = !net.RemoveMmcSSNetworkThrottling(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Отключает ограничение пропускной способности сети при фоновом аудио/видео (Discord, YouTube).");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Action buttons
    if (ImGui::Button("Применить ВСЕ сетевые твики (Sub-Tick Network Boost)", ImVec2(390, 32))) {
        is_status_error = !net.ApplyAllNetworkTweaks(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::SameLine();

    if (ImGui::Button("Восстановить стандартные параметры сети", ImVec2(300, 32))) {
        is_status_error = !net.RestoreNetworkDefaults(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
}

void Menu::RenderWindows() {
    auto& opt = Optimizer::Get();
    auto& win = opt.GetWindowsTweaks();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Системные твики задержек Windows & DWM (Устранение 1% Low фризов):");
    ImGui::TextWrapped("Устраняет микрозадержки Windows 10/11: хуки Xbox GameBar, квантование планировщика CPU, парковку процессорных ядер и принудительную оконную композицию DWM.");

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 1. GameBarPresenceWriter
    bool gbDisabled = win.IsGameBarDisabled();
    if (gbDisabled) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[ОТКЛЮЧЕН] GameBarPresenceWriter & GameDVR (Хуки оверлея Xbox сняты)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[АКТИВЕН] GameBarPresenceWriter (возможны просадки 1% Low на 10-15 мс)");
    }

    if (ImGui::Button("Отключить GameBarPresenceWriter & GameDVR", ImVec2(360, 28))) {
        is_status_error = !win.DisableGameBarPresence(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Устраняет фоновый процесс PresenceWriter, вызывающий статтеры при появлении врагов.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 2. Win32PrioritySeparation Scheduler Quantum
    DWORD prio = win.GetWin32PrioritySeparation();
    if (prio == 0x26) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[ОПТИМАЛЬНО] Win32PrioritySeparation = 0x26 (38 dec: короткие переменные кванты 3:1)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[СТАНДАРТ] Win32PrioritySeparation = 0x%02X (%u dec)", prio, prio);
    }

    if (ImGui::Button("Установить квант планировщика 0x26 (38 dec)", ImVec2(360, 28))) {
        is_status_error = !win.SetWin32PrioritySeparation(0x26, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Короткие переменные кванты обеспечивают максимальную отзывчивость активного игрового окна и мыши.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 3. CPU Core Unparking
    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Отключение парковки ядер CPU (CPMINCORES 100%):");
    ImGui::TextWrapped("Предотвращает уход ядер процессора в глубокие C-state во время раунда, устраняя задержку пробуждения ядер.");

    if (ImGui::Button("Отключить парковку ядер (100% CPMINCORES)", ImVec2(340, 28))) {
        is_status_error = !win.SetCoreUnparking(true, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Вернуть парковку по умолчанию", ImVec2(240, 28))) {
        is_status_error = !win.SetCoreUnparking(false, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 4. Fullscreen Optimizations Bypass
    bool fsoDisabled = win.IsFullscreenOptimizationDisabled();
    if (fsoDisabled) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[ОТКЛЮЧЕНО] Fullscreen Optimizations (iFlip аппаратный вывод активен)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[СТАНДАРТ] Fullscreen Optimizations активны в Windows DWM");
    }

    if (ImGui::Button("Отключить Fullscreen Optimizations для CS2", ImVec2(360, 28))) {
        is_status_error = !win.SetDisableFullscreenOptimizations("", true, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Включить обратно", ImVec2(160, 28))) {
        is_status_error = !win.SetDisableFullscreenOptimizations("", false, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Global Action Buttons
    if (ImGui::Button("Применить ВСЕ твики Windows", ImVec2(260, 32))) {
        is_status_error = !win.ApplyAllTweaks("", status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Восстановить стандартные параметры Windows", ImVec2(320, 32))) {
        is_status_error = !win.RestoreAllDefaults(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
}

void Menu::RenderCleaner() {
    auto& opt = Optimizer::Get();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Очистка кэша шейдеров (Устранение микрофризов):");
    ImGui::TextWrapped("Со временем кэш шейдеров DirectX и видеокарты забивается, вызывая резкие просадки FPS и статтеры при появлении врагов и гранат.");

    ImGui::Spacing();
    if (ImGui::Button("Очистить кэш шейдеров (DirectX, Intel, NVIDIA, AMD, Steam)", ImVec2(-1, 32))) {
        is_status_error = !opt.ClearShaderCache(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Очистка оперативной памяти (Standby RAM):");
    ImGui::TextWrapped("Очищает неиспользуемые системные кэши и рабочие наборы памяти перед матчем, освобождая память для CS2.");

    ImGui::Spacing();
    if (ImGui::Button("Очистить Standby RAM и рабочие наборы", ImVec2(340, 32))) {
        is_status_error = !opt.CleanStandbyRAM(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
}

void Menu::RenderLatency() {
    auto& opt = Optimizer::Get();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Высокоточный таймер Windows (0.5ms / 1.0ms Resolution):");
    ImGui::TextWrapped("Снижает квант планировщика с 15.6 мс до 0.5 мс через NtSetTimerResolution, минимизируя вариативность задержек мыши и тиков саб-тика.");

    ImGui::Spacing();
    bool is05ms = opt.IsTimer05msActive();
    if (is05ms) {
        ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "[АКТИВЕН] Таймер Windows: 0.5 ms (Динамический трекинг фокуса cs2.exe)");
    } else {
        ImGui::TextColored(ImVec4(0.9f, 0.6f, 0.3f, 1.0f), "[ОТКЛЮЧЕН] Таймер в стандартном режиме (15.6 ms)");
    }

    if (ImGui::Button(is05ms ? "Отключить 0.5ms таймер" : "Включить 0.5ms таймер", ImVec2(240, 28))) {
        opt.SetTimerResolution05ms(!is05ms);
        if (!is05ms) {
            opt.StartDynamicFocusTracking();
            status_banner = "0.5ms таймер активирован с динамическим отслеживанием фокуса CS2.";
        } else {
            opt.StopDynamicFocusTracking();
            status_banner = "Таймер возвращен к стандартному разрешению ОС.";
        }
        is_status_error = false;
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // CPU Affinity & Topology Isolation
    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Оптимизация топологии ядер CPU (Intel P-Cores & AMD Ryzen X3D CCD0):");
    ImGui::TextWrapped("Привязывает cs2.exe к производительным P-ядрам на Intel Alder/Raptor Lake или изолирует процесс на кристалле CCD0 с 3D V-Cache на AMD Ryzen (7900X3D/7950X3D).");

    ImGui::Spacing();
    if (ImGui::Button("Применить оптимальное аффинити ядер для CS2", ImVec2(370, 28))) {
        is_status_error = !opt.ApplyOptimalCpuAffinity(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Сбросить аффинити", ImVec2(180, 28))) {
        is_status_error = !opt.RestoreDefaultCpuAffinity(status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "Приоритет процесса CS2 (CPU Priority):");
    ImGui::TextWrapped("Защищает игру от конкуренции за CPU с фоновыми процессами (Discord, браузер).");

    ImGui::Spacing();
    if (ImGui::Button("Установить Высокий приоритет для CS2", ImVec2(300, 28))) {
        is_status_error = !opt.ApplyProcessPriority(status_banner, true);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Сбросить на Обычный", ImVec2(180, 28))) {
        is_status_error = !opt.ApplyProcessPriority(status_banner, false);
        std::cout << "[CMD] " << status_banner << "\n";
    }

    ImGui::Spacing();
    if (ImGui::Button("Включить Высокий приоритет навсегда (Windows IFEO)", ImVec2(380, 26))) {
        is_status_error = !opt.SetIfeoPriority(true, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
    ImGui::SameLine();
    if (ImGui::Button("Удалить IFEO твик", ImVec2(160, 26))) {
        is_status_error = !opt.SetIfeoPriority(false, status_banner);
        std::cout << "[CMD] " << status_banner << "\n";
    }
}

void Menu::RenderSafety() {
    ImGui::TextColored(ImVec4(0.3f, 0.95f, 0.4f, 1.0f), "ПОЛНАЯ БЕЗОПАСНОСТЬ ДЛЯ FACEIT И VAC:");
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::BulletText("Ноль обращений к памяти игры: нет функций чтения и записи (ReadProcessMemory / OpenProcess с VM правами).");
    ImGui::BulletText("Нет инъекций DLL: файлы игры не модифицируются.");
    ImGui::BulletText("Конфиги (.cfg) и параметры запуска Steam — это 100%% официальный функционал движка Source 2, разрешенный на всех лигах и турнирах.");
    ImGui::BulletText("Кнопка 'ВЕРНУТЬ НА ДЕФОЛТ' доступна в любой момент для мгновенного отката к заводским настройкам.");
}

void Menu::RenderHUD() {
    if (!show_hud)
        return;

    static int last_frame = -1;
    int current_frame = ImGui::GetFrameCount();
    if (last_frame == current_frame)
        return;
    last_frame = current_frame;

    auto d = ImGui::GetBackgroundDrawList();
    if (!d)
        return;

    auto& fg = framegen::FrameGenerator::Get();
    bool fg_active = fg.IsEnabled();

    float base_fps = fg.GetBaseFPS();
    if (base_fps <= 0.0f) {
        base_fps = ImGui::GetIO().Framerate;
    }
    if (base_fps <= 0.0f) {
        base_fps = 60.0f;
    }

    float gen_fps = fg.GetGeneratedFPS();
    float frametime_ms = fg.GetFrametimeMs();
    if (frametime_ms <= 0.0f && base_fps > 0.0f) {
        frametime_ms = 1000.0f / base_fps;
    }

    // Top-left coordinates conforming to test constraints (within 300x150 px box)
    const ImVec2 hud_pos(16.0f, 16.0f);
    const ImVec2 hud_size(210.0f, 82.0f);
    const ImVec2 pMin = hud_pos;
    const ImVec2 pMax = ImVec2(hud_pos.x + hud_size.x, hud_pos.y + hud_size.y);

    // Background: dark translucent rounded box
    d->AddRectFilled(pMin, pMax, IM_COL32(12, 14, 18, 225), 8.0f);

    // Border: accent color when FG active, subtle border when off
    ImU32 border_col = fg_active ? IM_COL32(0, 180, 255, 200) : IM_COL32(50, 60, 75, 180);
    d->AddRect(pMin, pMax, border_col, 8.0f, 0, 1.5f);

    // Status badge: [FG x2 ACTIVE] / [FG x3 ACTIVE] / [FG OFF]
    char badge[32];
    ImU32 badge_col;
    if (fg_active) {
        int mul = static_cast<int>(fg.GetMultiplier());
        snprintf(badge, sizeof(badge), "[FG x%d ACTIVE]", mul);
        badge_col = IM_COL32(40, 220, 130, 255);
    } else {
        snprintf(badge, sizeof(badge), "[FG OFF]");
        badge_col = IM_COL32(160, 165, 175, 255);
    }

    d->AddText(ImVec2(hud_pos.x + 10.0f, hud_pos.y + 8.0f), badge_col, badge);

    // Base FPS / Generated FPS
    char fps_text[64];
    if (fg_active) {
        snprintf(fps_text, sizeof(fps_text), "Base: %.1f | Gen: %.1f FPS", base_fps, gen_fps);
    } else {
        snprintf(fps_text, sizeof(fps_text), "FPS: %.1f", base_fps);
    }
    d->AddText(ImVec2(hud_pos.x + 10.0f, hud_pos.y + 30.0f), IM_COL32(245, 250, 255, 255), fps_text);

    // Frametime ms
    char ft_text[64];
    snprintf(ft_text, sizeof(ft_text), "Frametime: %.2f ms", frametime_ms);
    d->AddText(ImVec2(hud_pos.x + 10.0f, hud_pos.y + 52.0f), IM_COL32(180, 195, 215, 255), ft_text);
}
