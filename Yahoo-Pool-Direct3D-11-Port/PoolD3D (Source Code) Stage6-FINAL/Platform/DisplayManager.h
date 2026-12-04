// =============================================================================
//  DisplayManager.h - window modes, resolution list, Display menu + settings
//  dialog, hotkeys, DPI awareness and persistence for the D3D11 renderer.
//
//  Integration (see Stage1Demo.cpp for a complete example):
//    DisplayManager::EnableDpiAwareness();                 // before any window exists
//    display.LoadConfig(iniPath);
//    ... create window with display.WindowedStyle() ...
//    display.Attach(hwnd, &renderer, menuBar);             // builds the "Display" menu
//    display.Apply();                                      // window mode / size
//    WndProc:  WM_SIZE -> OnSize, WM_GETMINMAXINFO -> OnGetMinMaxInfo, WM_DPICHANGED -> OnDpiChanged,
//              WM_ACTIVATEAPP -> OnActivateApp, WM_COMMAND -> HandleCommand,
//              WM_KEYDOWN/WM_SYSKEYDOWN -> HandleKey, WM_INITMENUPOPUP -> UpdateMenuChecks,
//              mouse messages -> renderer.WindowToLogical(...)
// =============================================================================
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "../Gfx/Renderer.h"
#include "../Gfx/DisplayPresets.h"

namespace platform {

enum class WindowMode : int { Windowed = 0, BorderlessFullscreen = 1, ExclusiveFullscreen = 2 };

struct DisplayModeInfo { int w = 0, h = 0, hz = 0; };

struct DisplayConfig {
    WindowMode mode = WindowMode::Windowed;
    int  windowW = 1024, windowH = 700;               // windowed CLIENT size (physical pixels)
    int  windowX = INT_MIN, windowY = INT_MIN;        // last windowed position (INT_MIN = centre)
    int  fullW = 0, fullH = 0;                        // exclusive fullscreen mode (0 = desktop mode)
    gfx::ScaleMode scale = gfx::ScaleMode::Fit;
    bool vsync = true;
    int  msaa = 4;                                    // 1, 2, 4 or 8
    bool showFps = false;
};

// Command ids for the Display menu.  Chosen to stay clear of your resource.h (40001..40026).
enum : UINT {
    ID_DISPLAY_WIN_FIRST = 42000, ID_DISPLAY_WIN_LAST = 42099,     // windowed size presets
    ID_DISPLAY_FS_FIRST  = 42100, ID_DISPLAY_FS_LAST  = 42299,     // fullscreen display modes
    ID_DISPLAY_SCALE_FIT = 42300, ID_DISPLAY_SCALE_INT = 42301, ID_DISPLAY_SCALE_STRETCH = 42302,
    ID_DISPLAY_BORDERLESS = 42310, ID_DISPLAY_WINDOWED = 42311,
    ID_DISPLAY_VSYNC = 42312, ID_DISPLAY_SHOWFPS = 42313, ID_DISPLAY_DIALOG = 42314,
    ID_DISPLAY_MSAA_1 = 42320, ID_DISPLAY_MSAA_2 = 42321, ID_DISPLAY_MSAA_4 = 42322, ID_DISPLAY_MSAA_8 = 42323,
};

class DisplayManager {
public:
    ~DisplayManager();

    static void EnableDpiAwareness();                 // per-monitor v2 (falls back gracefully)

    void LoadConfig(const wchar_t* iniPath);          // [Display] section; call before creating the window
    void SaveConfig() const;
    DisplayConfig& Config() { return m_cfg; }
    DWORD WindowedStyle() const { return WS_OVERLAPPEDWINDOW; }
    DWORD WindowedExStyle() const { return 0; }

    // menuBar may be null (then use the settings dialog / hotkeys only).
    bool Attach(HWND hwnd, gfx::Renderer* renderer, HMENU menuBar, int insertPosition = -1);   // -1: append
    void Apply();                                     // (re)apply mode, size, scale, vsync, msaa
    void RestoreDesktop();                            // undo any display-mode change
    void Shutdown();                                  // save placement + config, restore desktop (call on exit)

    // ---- window message hooks ----
    void OnSize(int clientW, int clientH, bool minimized);
    void OnGetMinMaxInfo(MINMAXINFO* mmi) const;
    void OnDpiChanged(WPARAM wp, LPARAM lp);
    void OnActivateApp(bool active);
    bool HandleCommand(UINT id);                      // true if it was a Display command
    bool HandleKey(WPARAM vk, LPARAM lp);             // F11 / Alt+Enter
    void UpdateMenuChecks();
    void ShowSettingsDialog();

    bool IsFullscreen() const { return m_cfg.mode != WindowMode::Windowed; }
    const std::vector<DisplayModeInfo>& FullscreenModes() const { return m_modes; }
    const std::vector<gfx::SizePreset>& WindowedPresets() const { return m_presets; }
    void RefreshModeLists();                          // re-query the monitor the window is on

private:
    void BuildMenu();
    void ApplyWindowed();
    void ApplyBorderless();
    void ApplyExclusive();
    void SaveWindowedPlacement();
    void PushRendererSettings();
    bool GetMonitor(MONITORINFOEXW& mi) const;
    void SetMode(WindowMode m);

    HWND m_hwnd = nullptr;
    gfx::Renderer* m_r = nullptr;
    HMENU m_menuBar = nullptr, m_popup = nullptr, m_winMenu = nullptr, m_fsMenu = nullptr, m_scaleMenu = nullptr, m_aaMenu = nullptr;
    WindowMode m_applied = WindowMode::Windowed;
    bool m_hasApplied = false;
    bool m_menuAdded = false;
    int m_insertPos = -1;
    DisplayConfig m_cfg;
    std::wstring m_ini;
    std::vector<DisplayModeInfo> m_modes;
    std::vector<gfx::SizePreset> m_presets;
    bool m_modeChanged = false;                       // desktop currently switched by us
    std::wstring m_deviceName;
    bool m_applying = false;
    bool m_wasExclusiveBeforeDeactivate = false;
};

} // namespace platform
