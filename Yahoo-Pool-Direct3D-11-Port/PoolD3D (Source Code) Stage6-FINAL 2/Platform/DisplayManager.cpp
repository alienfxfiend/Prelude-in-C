// =============================================================================
//  DisplayManager.cpp
// =============================================================================
#include "DisplayManager.h"
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <map>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

namespace platform {

// ----------------------------------------------------------------- helpers ---
static int ClampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static UINT DpiForWindow(HWND h) {
    typedef UINT(WINAPI * Fn)(HWND);
    static Fn f = (Fn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    if (f && h) { UINT d = f(h); if (d) return d; }
    HDC dc = GetDC(nullptr); int d = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc);
    return d > 0 ? UINT(d) : 96u;
}

static bool ParseSize(const wchar_t* s, int& w, int& h) {
    int v[2] = { 0, 0 }, n = 0; bool in = false;
    for (; *s && n < 2; ++s) {
        if (*s >= L'0' && *s <= L'9') { v[n] = v[n] * 10 + (*s - L'0'); in = true; if (v[n] > 100000) return false; }
        else if (in) { ++n; in = false; }
    }
    if (in && n < 2) ++n;
    if (n < 2 || v[0] <= 0 || v[1] <= 0) return false;
    w = v[0]; h = v[1]; return true;
}

void DisplayManager::EnableDpiAwareness() {
    HMODULE u = GetModuleHandleW(L"user32.dll");
    typedef BOOL(WINAPI * SetCtx)(HANDLE);
    if (auto f = (SetCtx)GetProcAddress(u, "SetProcessDpiAwarenessContext"))
        if (f((HANDLE)(INT_PTR)-4)) return;                  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    typedef BOOL(WINAPI * SetAware)();
    if (auto g = (SetAware)GetProcAddress(u, "SetProcessDPIAware")) g();
}

DisplayManager::~DisplayManager() { RestoreDesktop(); }

// ------------------------------------------------------------------ config ---
void DisplayManager::LoadConfig(const wchar_t* ini) {
    m_ini = ini ? ini : L"";
    if (m_ini.empty()) return;
    auto gi = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"Display", k, d, m_ini.c_str())); };
    m_cfg.mode    = WindowMode(ClampI(gi(L"Mode", 0), 0, 2));
    m_cfg.windowW = ClampI(gi(L"WindowW", 1024), 320, 16384);
    m_cfg.windowH = ClampI(gi(L"WindowH", 700), 240, 16384);
    m_cfg.windowX = m_cfg.windowY = INT_MIN;                    // position is never restored: the window is always centred
    m_cfg.fullW   = ClampI(gi(L"FullW", 0), 0, 16384);
    m_cfg.fullH   = ClampI(gi(L"FullH", 0), 0, 16384);
    m_cfg.scale   = gfx::ScaleMode(ClampI(gi(L"Scale", 0), 0, 2));
    m_cfg.vsync   = gi(L"VSync", 1) != 0;
    int aa = gi(L"MSAA", 4); m_cfg.msaa = (aa == 1 || aa == 2 || aa == 4 || aa == 8) ? aa : 4;
    m_cfg.showFps = gi(L"ShowFps", 0) != 0;
}

void DisplayManager::SaveConfig() const {
    if (m_ini.empty()) return;
    auto wi = [&](const wchar_t* k, int v) { wchar_t b[32]; swprintf(b, 32, L"%d", v); WritePrivateProfileStringW(L"Display", k, b, m_ini.c_str()); };
    wi(L"Mode", int(m_cfg.mode)); wi(L"WindowW", m_cfg.windowW); wi(L"WindowH", m_cfg.windowH);
    wi(L"FullW", m_cfg.fullW); wi(L"FullH", m_cfg.fullH); wi(L"Scale", int(m_cfg.scale));
    wi(L"VSync", m_cfg.vsync ? 1 : 0); wi(L"MSAA", m_cfg.msaa); wi(L"ShowFps", m_cfg.showFps ? 1 : 0);
}

void DisplayManager::Shutdown() {
    // NOTE: by the time the message loop has ended the game window is already destroyed, so it must not be queried.
    // (The old code read an uninitialised RECT here and saved a garbage position such as 0,0 -> window docked to the left edge.)
    if (m_hwnd && IsWindow(m_hwnd) && m_cfg.mode == WindowMode::Windowed) SaveWindowedPlacement();
    SaveConfig();
    RestoreDesktop();
}

// ------------------------------------------------------------ monitor info ---
bool DisplayManager::GetMonitor(MONITORINFOEXW& mi) const {
    ZeroMemory(&mi, sizeof(mi)); mi.cbSize = sizeof(mi);
    HMONITOR mon = m_hwnd ? MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST)
                          : MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    return GetMonitorInfoW(mon, reinterpret_cast<MONITORINFO*>(&mi)) != FALSE;
}

void DisplayManager::RefreshModeLists() {
    MONITORINFOEXW mi;
    if (!GetMonitor(mi)) return;
    m_deviceName = mi.szDevice;

    std::map<std::pair<int, int>, int> best;                 // (w,h) -> highest refresh
    DEVMODEW dm = {}; dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(mi.szDevice, i, &dm); ++i) {
        if (dm.dmBitsPerPel < 24 || dm.dmPelsWidth < 640 || dm.dmPelsHeight < 480) continue;
        auto key = std::make_pair(int(dm.dmPelsWidth), int(dm.dmPelsHeight));
        int& hz = best[key]; hz = std::max(hz, int(dm.dmDisplayFrequency));
    }
    std::vector<DisplayModeInfo> modes;
    for (auto& kv : best) modes.push_back({ kv.first.first, kv.first.second, kv.second });
    std::sort(modes.begin(), modes.end(), [](const DisplayModeInfo& a, const DisplayModeInfo& b) {
        long long aa = 1LL * a.w * a.h, bb = 1LL * b.w * b.h; return aa != bb ? aa < bb : a.w < b.w; });
    if (modes.size() > 200) modes.erase(modes.begin(), modes.end() - 200);

    // largest windowed client size that fits the usable desktop (frame + menu bar subtracted)
    RECT fr = { 0, 0, 0, 0 };
    AdjustWindowRectEx(&fr, WindowedStyle(), m_menuBar != nullptr, WindowedExStyle());
    int maxW = (mi.rcWork.right - mi.rcWork.left) - (fr.right - fr.left);
    int maxH = (mi.rcWork.bottom - mi.rcWork.top) - (fr.bottom - fr.top);
    auto presets = gfx::BuildWindowedPresets(maxW, maxH);
    if (presets.empty()) presets.push_back({ std::max(320, maxW), std::max(240, maxH) });
    if (presets.size() > 100) presets.resize(100);

    bool changed = presets.size() != m_presets.size() || modes.size() != m_modes.size();
    m_modes.swap(modes); m_presets.swap(presets);
    if (changed) BuildMenu();
}

// -------------------------------------------------------------------- menu ---
static void AddItem(HMENU m, UINT id, const wchar_t* text) { AppendMenuW(m, MF_STRING, id, text); }

void DisplayManager::BuildMenu() {
    if (!m_menuBar) return;
    if (!m_popup) {
        m_popup = CreatePopupMenu();
        if (m_insertPos >= 0) InsertMenuW(m_menuBar, UINT(m_insertPos), MF_BYPOSITION | MF_POPUP, reinterpret_cast<UINT_PTR>(m_popup), L"&Display");
        else AppendMenuW(m_menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(m_popup), L"&Display");
        m_menuAdded = true;
    }
    while (GetMenuItemCount(m_popup) > 0) DeleteMenu(m_popup, 0, MF_BYPOSITION);   // also destroys old submenus

    wchar_t buf[96];
    m_winMenu = CreatePopupMenu();
    for (size_t i = 0; i < m_presets.size() && i < 100; ++i) {
        const auto& p = m_presets[i];
        double s = p.w / 1024.0;
        if (std::abs(p.h - 700.0 * s) < 1.5) swprintf(buf, 96, L"%d x %d    (%.3gx native)", p.w, p.h, s);
        else swprintf(buf, 96, L"%d x %d", p.w, p.h);
        AddItem(m_winMenu, UINT(ID_DISPLAY_WIN_FIRST + i), buf);
    }
    AppendMenuW(m_popup, MF_POPUP, reinterpret_cast<UINT_PTR>(m_winMenu), L"&Windowed Size");

    m_fsMenu = CreatePopupMenu();
    AddItem(m_fsMenu, ID_DISPLAY_BORDERLESS, L"Desktop resolution (borderless)\tF11");
    AppendMenuW(m_fsMenu, MF_SEPARATOR, 0, nullptr);
    for (size_t i = 0; i < m_modes.size() && i < 200; ++i) {
        swprintf(buf, 96, L"%d x %d  @ %d Hz", m_modes[i].w, m_modes[i].h, m_modes[i].hz);
        AddItem(m_fsMenu, UINT(ID_DISPLAY_FS_FIRST + i), buf);
    }
    AppendMenuW(m_popup, MF_POPUP, reinterpret_cast<UINT_PTR>(m_fsMenu), L"&Fullscreen Resolution");
    AddItem(m_popup, ID_DISPLAY_WINDOWED, L"Return to &Windowed");
    AppendMenuW(m_popup, MF_SEPARATOR, 0, nullptr);

    m_scaleMenu = CreatePopupMenu();
    AddItem(m_scaleMenu, ID_DISPLAY_SCALE_FIT, L"&Fit (keep aspect ratio)");
    AddItem(m_scaleMenu, ID_DISPLAY_SCALE_INT, L"&Integer scale (pixel exact)");
    AddItem(m_scaleMenu, ID_DISPLAY_SCALE_STRETCH, L"&Stretch to window");
    AppendMenuW(m_popup, MF_POPUP, reinterpret_cast<UINT_PTR>(m_scaleMenu), L"&Scaling");

    m_aaMenu = CreatePopupMenu();
    AddItem(m_aaMenu, ID_DISPLAY_MSAA_1, L"Off");
    AddItem(m_aaMenu, ID_DISPLAY_MSAA_2, L"2x MSAA");
    AddItem(m_aaMenu, ID_DISPLAY_MSAA_4, L"4x MSAA");
    AddItem(m_aaMenu, ID_DISPLAY_MSAA_8, L"8x MSAA");
    AppendMenuW(m_popup, MF_POPUP, reinterpret_cast<UINT_PTR>(m_aaMenu), L"&Anti-aliasing");

    AddItem(m_popup, ID_DISPLAY_VSYNC, L"&VSync");
    AddItem(m_popup, ID_DISPLAY_SHOWFPS, L"Show F&PS");
    AppendMenuW(m_popup, MF_SEPARATOR, 0, nullptr);
    AddItem(m_popup, ID_DISPLAY_DIALOG, L"Display &Settings...");
    DrawMenuBar(m_hwnd);
    UpdateMenuChecks();
}

static void RadioByPos(HMENU m, int count, int sel) {
    for (int i = 0; i < count; ++i) CheckMenuItem(m, UINT(i), MF_BYPOSITION | (i == sel ? MF_CHECKED : MF_UNCHECKED));
}

void DisplayManager::UpdateMenuChecks() {
    if (!m_popup) return;
    int sel = -1;
    if (m_cfg.mode == WindowMode::Windowed)
        for (size_t i = 0; i < m_presets.size(); ++i) if (m_presets[i].w == m_cfg.windowW && m_presets[i].h == m_cfg.windowH) sel = int(i);
    RadioByPos(m_winMenu, int(m_presets.size()), sel);

    for (size_t i = 0; i < m_modes.size(); ++i)
        CheckMenuItem(m_fsMenu, UINT(ID_DISPLAY_FS_FIRST + i), MF_BYCOMMAND |
            ((m_cfg.mode == WindowMode::ExclusiveFullscreen && m_modes[i].w == m_cfg.fullW && m_modes[i].h == m_cfg.fullH) ? MF_CHECKED : MF_UNCHECKED));
    bool desk = m_cfg.mode == WindowMode::BorderlessFullscreen || (m_cfg.mode == WindowMode::ExclusiveFullscreen && m_cfg.fullW == 0);
    CheckMenuItem(m_fsMenu, ID_DISPLAY_BORDERLESS, MF_BYCOMMAND | (desk ? MF_CHECKED : MF_UNCHECKED));
    RadioByPos(m_scaleMenu, 3, int(m_cfg.scale));
    RadioByPos(m_aaMenu, 4, m_cfg.msaa == 1 ? 0 : m_cfg.msaa == 2 ? 1 : m_cfg.msaa == 4 ? 2 : 3);
    CheckMenuItem(m_popup, ID_DISPLAY_VSYNC, MF_BYCOMMAND | (m_cfg.vsync ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(m_popup, ID_DISPLAY_SHOWFPS, MF_BYCOMMAND | (m_cfg.showFps ? MF_CHECKED : MF_UNCHECKED));
}

// ------------------------------------------------------------------ attach ---
bool DisplayManager::Attach(HWND hwnd, gfx::Renderer* renderer, HMENU menuBar, int insertPosition) {
    m_hwnd = hwnd; m_r = renderer; m_menuBar = menuBar; m_insertPos = insertPosition;
    RefreshModeLists();
    BuildMenu();
    return m_hwnd && m_r;
}

void DisplayManager::PushRendererSettings() {
    if (!m_r) return;
    m_r->SetScaleMode(m_cfg.scale);
    m_r->SetVSync(m_cfg.vsync);
    if (!m_r->SetMsaa(m_cfg.msaa)) m_cfg.msaa = m_r->MsaaSamples();   // unsupported level: keep what the GPU has
}

void DisplayManager::Apply() {
    if (!m_hwnd || m_applying) return;
    m_applying = true;
    RefreshModeLists();
    switch (m_cfg.mode) {
    case WindowMode::Windowed:            ApplyWindowed();  break;
    case WindowMode::BorderlessFullscreen:ApplyBorderless();break;
    case WindowMode::ExclusiveFullscreen: ApplyExclusive(); break;
    }
    m_applied = m_cfg.mode; m_hasApplied = true;
    PushRendererSettings();
    UpdateMenuChecks();
    m_applying = false;
}

void DisplayManager::SaveWindowedPlacement() {
    if (!m_hwnd || !IsWindow(m_hwnd) || IsIconic(m_hwnd) || IsZoomed(m_hwnd)) return;
    if (m_hasApplied && m_applied != WindowMode::Windowed) return;
    RECT cr = {};
    if (GetClientRect(m_hwnd, &cr) && cr.right > 0 && cr.bottom > 0) { m_cfg.windowW = cr.right; m_cfg.windowH = cr.bottom; }   // size only
}

void DisplayManager::RestoreDesktop() {
    if (m_modeChanged) {
        ChangeDisplaySettingsExW(m_deviceName.empty() ? nullptr : m_deviceName.c_str(), nullptr, nullptr, 0, nullptr);
        m_modeChanged = false;
    }
}

void DisplayManager::ApplyWindowed() {
    RestoreDesktop();
    const DWORD style = WindowedStyle() | WS_VISIBLE, ex = WindowedExStyle();

    // Settings such as VSync / MSAA / scaling re-run Apply(): if the window is already windowed at the right size, leave it
    // exactly where the user put it (do not snap it back to the centre every time).
    if (m_hasApplied && m_applied == WindowMode::Windowed && !IsZoomed(m_hwnd) && !IsIconic(m_hwnd)) {
        RECT cur = {};
        if (GetClientRect(m_hwnd, &cur) && cur.right == m_cfg.windowW && cur.bottom == m_cfg.windowH) {
            if (m_r) m_r->Resize(cur.right, cur.bottom);
            return;
        }
    }

    SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, ex);
    if (m_menuBar) SetMenu(m_hwnd, m_menuBar);
    if (IsZoomed(m_hwnd) || IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);

    MONITORINFOEXW mi; GetMonitor(mi);
    const RECT work = mi.rcWork;
    const int workW = work.right - work.left, workH = work.bottom - work.top;
    RECT r = { 0, 0, m_cfg.windowW, m_cfg.windowH };
    AdjustWindowRectEx(&r, style, m_menuBar != nullptr, ex);
    int ww = std::min(int(r.right - r.left), workW), wh = std::min(int(r.bottom - r.top), workH);
    auto centre = [&](int w, int h, int& x, int& y) {
        x = work.left + (workW - w) / 2;                                   // always centred on this monitor's usable area
        y = work.top + (workH - h) / 2;
    };
    int x, y; centre(ww, wh, x, y);
    SetWindowPos(m_hwnd, HWND_NOTOPMOST, x, y, ww, wh, SWP_FRAMECHANGED | SWP_SHOWWINDOW);

    RECT cr; GetClientRect(m_hwnd, &cr);                                   // the menu bar may have wrapped onto 2 lines
    int dh = m_cfg.windowH - cr.bottom;
    if (dh != 0 && wh + dh <= workH) {
        wh += dh; centre(ww, wh, x, y);                                    // re-centre with the corrected height
        SetWindowPos(m_hwnd, nullptr, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
        GetClientRect(m_hwnd, &cr);
    }
    m_cfg.windowW = cr.right; m_cfg.windowH = cr.bottom;                   // record what we really got
    if (m_r) m_r->Resize(cr.right, cr.bottom);
}

void DisplayManager::ApplyBorderless() {
    if (m_hasApplied && m_applied == WindowMode::Windowed) SaveWindowedPlacement();
    RestoreDesktop();
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, 0);
    if (m_menuBar) SetMenu(m_hwnd, nullptr);
    MONITORINFOEXW mi; GetMonitor(mi);
    const RECT& m = mi.rcMonitor;
    SetWindowPos(m_hwnd, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    RECT cr; GetClientRect(m_hwnd, &cr);
    if (m_r) m_r->Resize(cr.right, cr.bottom);
}

void DisplayManager::ApplyExclusive() {
    if (m_cfg.fullW <= 0 || m_cfg.fullH <= 0) { ApplyBorderless(); return; }     // "desktop resolution"
    if (m_hasApplied && m_applied == WindowMode::Windowed) SaveWindowedPlacement();
    DEVMODEW dm = {}; dm.dmSize = sizeof(dm);
    dm.dmPelsWidth = m_cfg.fullW; dm.dmPelsHeight = m_cfg.fullH; dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    for (auto& md : m_modes) if (md.w == m_cfg.fullW && md.h == m_cfg.fullH) { dm.dmDisplayFrequency = md.hz; dm.dmFields |= DM_DISPLAYFREQUENCY; break; }
    LONG res = ChangeDisplaySettingsExW(m_deviceName.c_str(), &dm, nullptr, CDS_FULLSCREEN, nullptr);
    if (res != DISP_CHANGE_SUCCESSFUL) {                                          // driver refused: stay on the desktop mode
        m_cfg.mode = WindowMode::BorderlessFullscreen;
        ApplyBorderless();
        return;
    }
    m_modeChanged = true;
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, 0);
    if (m_menuBar) SetMenu(m_hwnd, nullptr);
    MONITORINFOEXW mi; GetMonitor(mi);                                            // rect changed with the mode
    const RECT& m = mi.rcMonitor;
    SetWindowPos(m_hwnd, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    RECT cr; GetClientRect(m_hwnd, &cr);
    if (m_r) m_r->Resize(cr.right, cr.bottom);
}

void DisplayManager::SetMode(WindowMode m) { m_cfg.mode = m; Apply(); SaveConfig(); }

// --------------------------------------------------------------- messages ---
void DisplayManager::OnSize(int w, int h, bool minimized) {
    if (minimized || w <= 0 || h <= 0 || !m_r) return;
    m_r->Resize(w, h);
    if (!m_applying && m_cfg.mode == WindowMode::Windowed && m_hwnd && !IsZoomed(m_hwnd)) { m_cfg.windowW = w; m_cfg.windowH = h; }
}

void DisplayManager::OnGetMinMaxInfo(MINMAXINFO* mmi) const {
    RECT r = { 0, 0, 480, 330 };
    AdjustWindowRectEx(&r, WindowedStyle(), m_menuBar != nullptr, WindowedExStyle());
    mmi->ptMinTrackSize.x = r.right - r.left;
    mmi->ptMinTrackSize.y = r.bottom - r.top;
}

void DisplayManager::OnDpiChanged(WPARAM, LPARAM lp) {
    if (m_cfg.mode != WindowMode::Windowed || !lp) return;
    const RECT* r = reinterpret_cast<const RECT*>(lp);
    SetWindowPos(m_hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
}

void DisplayManager::OnActivateApp(bool active) {
    if (m_applying || m_cfg.mode != WindowMode::ExclusiveFullscreen) return;
    if (!active) {                                    // alt-tab: give the desktop its resolution back
        RestoreDesktop();
        ShowWindow(m_hwnd, SW_MINIMIZE);
    } else if (!m_modeChanged) {
        ShowWindow(m_hwnd, SW_RESTORE);
        Apply();
    }
}

bool DisplayManager::HandleKey(WPARAM vk, LPARAM lp) {
    bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (vk == VK_F11 || (vk == VK_RETURN && alt)) {
        if (!(lp & (1 << 30))) SetMode(IsFullscreen() ? WindowMode::Windowed : WindowMode::BorderlessFullscreen);
        return true;
    }
    return false;
}

bool DisplayManager::HandleCommand(UINT id) {
    if (id < ID_DISPLAY_WIN_FIRST || id > ID_DISPLAY_MSAA_8) return false;
    if (id >= ID_DISPLAY_WIN_FIRST && id <= ID_DISPLAY_WIN_LAST) {
        size_t i = id - ID_DISPLAY_WIN_FIRST;
        if (i < m_presets.size()) { m_cfg.windowW = m_presets[i].w; m_cfg.windowH = m_presets[i].h; m_cfg.windowX = m_cfg.windowY = INT_MIN; SetMode(WindowMode::Windowed); }
        return true;
    }
    if (id >= ID_DISPLAY_FS_FIRST && id <= ID_DISPLAY_FS_LAST) {
        size_t i = id - ID_DISPLAY_FS_FIRST;
        if (i < m_modes.size()) { m_cfg.fullW = m_modes[i].w; m_cfg.fullH = m_modes[i].h; SetMode(WindowMode::ExclusiveFullscreen); }
        return true;
    }
    switch (id) {
    case ID_DISPLAY_BORDERLESS: m_cfg.fullW = m_cfg.fullH = 0; SetMode(WindowMode::BorderlessFullscreen); break;
    case ID_DISPLAY_WINDOWED:   SetMode(WindowMode::Windowed); break;
    case ID_DISPLAY_SCALE_FIT:     m_cfg.scale = gfx::ScaleMode::Fit; Apply(); SaveConfig(); break;
    case ID_DISPLAY_SCALE_INT:     m_cfg.scale = gfx::ScaleMode::IntegerFit; Apply(); SaveConfig(); break;
    case ID_DISPLAY_SCALE_STRETCH: m_cfg.scale = gfx::ScaleMode::Stretch; Apply(); SaveConfig(); break;
    case ID_DISPLAY_VSYNC:   m_cfg.vsync = !m_cfg.vsync; Apply(); SaveConfig(); break;
    case ID_DISPLAY_SHOWFPS: m_cfg.showFps = !m_cfg.showFps; UpdateMenuChecks(); SaveConfig(); break;
    case ID_DISPLAY_MSAA_1: m_cfg.msaa = 1; Apply(); SaveConfig(); break;
    case ID_DISPLAY_MSAA_2: m_cfg.msaa = 2; Apply(); SaveConfig(); break;
    case ID_DISPLAY_MSAA_4: m_cfg.msaa = 4; Apply(); SaveConfig(); break;
    case ID_DISPLAY_MSAA_8: m_cfg.msaa = 8; Apply(); SaveConfig(); break;
    case ID_DISPLAY_DIALOG: ShowSettingsDialog(); break;
    default: return false;
    }
    return true;
}

// ================================================================ dialog ====
namespace {
enum { C_MODE = 201, C_WIN, C_FULL, C_SCALE, C_AA, C_VSYNC, C_FPS, C_OK = 301, C_APPLY, C_CANCEL };

struct DlgState {
    DisplayManager* dm = nullptr;
    HWND hwnd = nullptr, owner = nullptr;
    HWND cbMode = nullptr, cbWin = nullptr, cbFull = nullptr, cbScale = nullptr, cbAA = nullptr, chkVsync = nullptr, chkFps = nullptr;
    HFONT font = nullptr;
    bool done = false;
};

void UpdateEnabled(DlgState* s) {
    int mode = int(SendMessageW(s->cbMode, CB_GETCURSEL, 0, 0));
    EnableWindow(s->cbWin, mode == 0);
    EnableWindow(s->cbFull, mode == 2);
}

// copy dialog values into the manager's config and apply
void ApplyFromDialog(DlgState* s) {
    DisplayConfig& c = s->dm->Config();
    int mode = ClampI(int(SendMessageW(s->cbMode, CB_GETCURSEL, 0, 0)), 0, 2);
    wchar_t txt[64] = {}; GetWindowTextW(s->cbWin, txt, 64);
    int w, h;
    if (ParseSize(txt, w, h)) { c.windowW = ClampI(w, 480, 16384); c.windowH = ClampI(h, 330, 16384); c.windowX = c.windowY = INT_MIN; }
    int fi = int(SendMessageW(s->cbFull, CB_GETCURSEL, 0, 0));
    const auto& modes = s->dm->FullscreenModes();
    if (fi <= 0 || size_t(fi - 1) >= modes.size()) { c.fullW = c.fullH = 0; }
    else { c.fullW = modes[fi - 1].w; c.fullH = modes[fi - 1].h; }
    c.scale = gfx::ScaleMode(ClampI(int(SendMessageW(s->cbScale, CB_GETCURSEL, 0, 0)), 0, 2));
    static const int aa[4] = { 1, 2, 4, 8 };
    c.msaa = aa[ClampI(int(SendMessageW(s->cbAA, CB_GETCURSEL, 0, 0)), 0, 3)];
    c.vsync = SendMessageW(s->chkVsync, BM_GETCHECK, 0, 0) == BST_CHECKED;
    c.showFps = SendMessageW(s->chkFps, BM_GETCHECK, 0, 0) == BST_CHECKED;
    c.mode = WindowMode(mode);
    s->dm->Apply();
    s->dm->SaveConfig();
}

LRESULT CALLBACK DlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    DlgState* s = reinterpret_cast<DlgState*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
    case WM_COMMAND:
        if (!s) break;
        if (LOWORD(w) == C_MODE && HIWORD(w) == CBN_SELCHANGE) { UpdateEnabled(s); return 0; }
        if (LOWORD(w) == C_OK)     { ApplyFromDialog(s); s->done = true; return 0; }
        if (LOWORD(w) == C_APPLY)  { ApplyFromDialog(s); return 0; }
        if (LOWORD(w) == C_CANCEL || LOWORD(w) == IDCANCEL) { s->done = true; return 0; }
        break;
    case WM_CLOSE: if (s) s->done = true; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
} // namespace

void DisplayManager::ShowSettingsDialog() {
    static bool registered = false;
    HINSTANCE hi = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = DlgProc; wc.hInstance = hi; wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1); wc.lpszClassName = L"PoolDisplayDlg";
        RegisterClassW(&wc); registered = true;
    }
    DlgState st; st.dm = this; st.owner = m_hwnd;
    const UINT dpi = DpiForWindow(m_hwnd);
    auto S = [&](int v) { return MulDiv(v, int(dpi), 96); };

    NONCLIENTMETRICSW ncm = {}; ncm.cbSize = sizeof(ncm);
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    ncm.lfMessageFont.lfHeight = -MulDiv(9, int(dpi), 72);
    st.font = CreateFontIndirectW(&ncm.lfMessageFont);

    const int W = 460, H = 372;
    RECT r = { 0, 0, S(W), S(H) };
    AdjustWindowRectEx(&r, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    RECT orc = { 0, 0, 800, 600 }; if (m_hwnd) GetWindowRect(m_hwnd, &orc);
    int x = orc.left + ((orc.right - orc.left) - (r.right - r.left)) / 2, y = orc.top + ((orc.bottom - orc.top) - (r.bottom - r.top)) / 2;
    st.hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"PoolDisplayDlg", L"Display Settings", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                              x, y, r.right - r.left, r.bottom - r.top, m_hwnd, nullptr, hi, nullptr);
    SetWindowLongPtrW(st.hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&st));

    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int cx, int cy, int cw, int ch, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(cx), S(cy), S(cw), S(ch), st.hwnd,
                                 reinterpret_cast<HMENU>(INT_PTR(id)), hi, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(st.font), TRUE);
        return c;
    };
    const DWORD cbs = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
    int row = 16;
    mk(L"STATIC", L"Window mode:", 0, 16, row + 4, 130, 20, 0);
    st.cbMode = mk(L"COMBOBOX", L"", cbs, 150, row, 290, 200, C_MODE); row += 34;
    mk(L"STATIC", L"Windowed size:", 0, 16, row + 4, 130, 20, 0);
    st.cbWin = mk(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, 150, row, 290, 220, C_WIN); row += 34;
    mk(L"STATIC", L"Fullscreen resolution:", 0, 16, row + 4, 130, 20, 0);
    st.cbFull = mk(L"COMBOBOX", L"", cbs, 150, row, 290, 220, C_FULL); row += 34;
    mk(L"STATIC", L"Scaling:", 0, 16, row + 4, 130, 20, 0);
    st.cbScale = mk(L"COMBOBOX", L"", cbs, 150, row, 290, 200, C_SCALE); row += 34;
    mk(L"STATIC", L"Anti-aliasing:", 0, 16, row + 4, 130, 20, 0);
    st.cbAA = mk(L"COMBOBOX", L"", cbs, 150, row, 290, 200, C_AA); row += 36;
    st.chkVsync = mk(L"BUTTON", L"Vertical sync (VSync)", WS_TABSTOP | BS_AUTOCHECKBOX, 150, row, 290, 22, C_VSYNC); row += 26;
    st.chkFps = mk(L"BUTTON", L"Show FPS counter", WS_TABSTOP | BS_AUTOCHECKBOX, 150, row, 290, 22, C_FPS); row += 32;
    mk(L"STATIC", L"The table is always drawn at its native 1024 x 700 layout and scaled to fit any resolution or window size.",
       0, 16, row, 424, 36, 0);
    mk(L"BUTTON", L"OK", WS_TABSTOP | BS_DEFPUSHBUTTON, 190, H - 44, 80, 26, C_OK);
    mk(L"BUTTON", L"Apply", WS_TABSTOP | BS_PUSHBUTTON, 276, H - 44, 80, 26, C_APPLY);
    mk(L"BUTTON", L"Cancel", WS_TABSTOP | BS_PUSHBUTTON, 362, H - 44, 80, 26, C_CANCEL);

    // ---- fill the controls from the current config ----
    wchar_t buf[96];
    for (const wchar_t* t : { L"Windowed", L"Borderless fullscreen (desktop resolution)", L"Fullscreen (change display resolution)" })
        SendMessageW(st.cbMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));
    SendMessageW(st.cbMode, CB_SETCURSEL, int(m_cfg.mode), 0);
    for (auto& p : m_presets) { swprintf(buf, 96, L"%d x %d", p.w, p.h); SendMessageW(st.cbWin, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(buf)); }
    swprintf(buf, 96, L"%d x %d", m_cfg.windowW, m_cfg.windowH); SetWindowTextW(st.cbWin, buf);
    SendMessageW(st.cbFull, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Desktop resolution"));
    int fsel = 0;
    for (size_t i = 0; i < m_modes.size(); ++i) {
        swprintf(buf, 96, L"%d x %d  @ %d Hz", m_modes[i].w, m_modes[i].h, m_modes[i].hz);
        SendMessageW(st.cbFull, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(buf));
        if (m_modes[i].w == m_cfg.fullW && m_modes[i].h == m_cfg.fullH) fsel = int(i) + 1;
    }
    SendMessageW(st.cbFull, CB_SETCURSEL, fsel, 0);
    for (const wchar_t* t : { L"Fit (keep aspect ratio)", L"Integer scale (pixel exact)", L"Stretch to window" })
        SendMessageW(st.cbScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));
    SendMessageW(st.cbScale, CB_SETCURSEL, int(m_cfg.scale), 0);
    for (const wchar_t* t : { L"Off", L"2x MSAA", L"4x MSAA", L"8x MSAA" })
        SendMessageW(st.cbAA, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(t));
    SendMessageW(st.cbAA, CB_SETCURSEL, m_cfg.msaa == 1 ? 0 : m_cfg.msaa == 2 ? 1 : m_cfg.msaa == 4 ? 2 : 3, 0);
    SendMessageW(st.chkVsync, BM_SETCHECK, m_cfg.vsync ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(st.chkFps, BM_SETCHECK, m_cfg.showFps ? BST_CHECKED : BST_UNCHECKED, 0);
    UpdateEnabled(&st);

    // ---- modal loop ----
    if (m_hwnd) EnableWindow(m_hwnd, FALSE);
    ShowWindow(st.hwnd, SW_SHOW);
    MSG msg;
    while (!st.done) {
        BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got == 0) { PostQuitMessage(int(msg.wParam)); break; }
        if (got < 0) break;
        if (!IsDialogMessageW(st.hwnd, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if (m_hwnd) { EnableWindow(m_hwnd, TRUE); SetForegroundWindow(m_hwnd); }
    DestroyWindow(st.hwnd);
    if (st.font) DeleteObject(st.font);
}

} // namespace platform
