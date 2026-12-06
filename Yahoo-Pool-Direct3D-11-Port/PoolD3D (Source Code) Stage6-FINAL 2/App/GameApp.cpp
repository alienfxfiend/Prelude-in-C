// =============================================================================
//  GameApp.cpp - application object, startup (was wWinMain), rendering and the new-subsystem hooks.
// =============================================================================
#include "AppGlobals.h"
#include "Win32Prelude.h"

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")   // visual styles for the dialogs
#endif

namespace app {

GameApp::GameApp()
    : ai(game.model, game.rules),
      env(game.model, settings, game.table, game.rules, ai),
      scene(env),
      net(game, settings) {
    game.SetEvents(&m_events);
    game.SetAI(&ai);
    net.SetObserver(&m_netUI);
}

GameApp::~GameApp() {
    if (m_gdiplusStarted) Gdiplus::GdiplusShutdown(m_gdiplusToken);
}

// ---- settings file next to the executable ----
std::wstring GameApp::SettingsPath() const {
    wchar_t path[MAX_PATH]; GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p = path; size_t slash = p.find_last_of(L"\\/");
    return (slash == std::wstring::npos ? L"" : p.substr(0, slash + 1)) + pool::settings::kDefaultFileName;
}
void GameApp::SaveSettings() { pool::settings::Save(pool::settings::ToUtf8(SettingsPath()), game.model, settings); }
void GameApp::LoadSettings() { pool::settings::Load(pool::settings::ToUtf8(SettingsPath()), game.model, settings); }

// ---- mouse: client pixels -> logical coordinates (the whole game logic stays in 1024 x 700 space) ----
int GameApp::MouseX(LPARAM lParam) const {
    gfx::Vec2 p = renderer.WindowToLogical(gfx::Vec2(float(GET_X_LPARAM(lParam)), float(GET_Y_LPARAM(lParam))));
    return static_cast<int>(std::lround(p.x));
}
int GameApp::MouseY(LPARAM lParam) const {
    gfx::Vec2 p = renderer.WindowToLogical(gfx::Vec2(float(GET_X_LPARAM(lParam)), float(GET_Y_LPARAM(lParam))));
    return static_cast<int>(std::lround(p.y));
}

// ---- one frame (was OnPaint) ----
void GameApp::RenderFrame() {
    if (!hwnd) return;
    if (renderer.IsDeviceLost()) { renderer.Recover(); display.Apply(); }          // GPU reset / driver update
    if (!renderer.BeginFrame()) return;
    env.BeginFrame(GetTickCount64());
    scene.Render(renderer);

    // ---- frame-rate counter: the "Show FPS" item of the Display menu ----
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&freq);
    if (m_lastFrame.QuadPart != 0) {
        double dt = double(now.QuadPart - m_lastFrame.QuadPart) / double(freq.QuadPart);
        if (dt > 0.0) { double inst = 1.0 / dt; m_fps = (m_fps <= 0.0) ? inst : m_fps * 0.92 + inst * 0.08; }   // smoothed
    }
    m_lastFrame = now;
    if (display.Config().showFps) {
        const gfx::FrameStats& st = renderer.Stats();
        wchar_t text[96];
        swprintf(text, 96, L"%.0f FPS   %d draws   %.1fk verts", m_fps, st.drawCalls, st.vertices / 1000.0);
        gfx::TextFormat fmt; fmt.family = L"Segoe UI"; fmt.size = 13.f; fmt.bold = true; fmt.wrap = false; fmt.textAlign = gfx::TextAlign::Center; fmt.paraAlign = gfx::ParaAlign::Center;
        renderer.SetTransform(gfx::Matrix3x2::Identity());
        const gfx::Rect box(renderer.LogicalWidth() - 262.f, renderer.LogicalHeight() - 30.f, renderer.LogicalWidth() - 8.f, renderer.LogicalHeight() - 8.f);
        renderer.FillRoundedRect(box, 6.f, 6.f, gfx::Color(0.f, 0.f, 0.f, 0.62f));
        renderer.DrawRoundedRect(box, 6.f, 6.f, gfx::Color(1.f, 0.85f, 0.25f, 0.8f), 1.f);
#pragma push_macro("DrawText")
#undef DrawText                                   // windows.h maps DrawText -> DrawTextW; our renderer method keeps its name
        renderer.DrawText(text, fmt, box, gfx::Color(1.f, 0.9f, 0.35f));
#pragma pop_macro("DrawText")
    }
    renderer.EndFrame();
}

// ---- messages for the subsystems that did not exist in the original ----
bool GameApp::PreHandle(HWND, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result) {
    result = 0;
    switch (msg) {
    case WM_SIZE:           display.OnSize(LOWORD(lParam), HIWORD(lParam), wParam == SIZE_MINIMIZED); return true;
    case WM_GETMINMAXINFO:  display.OnGetMinMaxInfo(reinterpret_cast<MINMAXINFO*>(lParam)); return true;
    case WM_DPICHANGED:     display.OnDpiChanged(wParam, lParam); return true;
    case WM_ACTIVATEAPP:    display.OnActivateApp(wParam != 0); return false;
    case WM_INITMENUPOPUP:  display.UpdateMenuChecks(); return false;
    case WM_ERASEBKGND:     result = 1; return true;                                  // no GDI background: the GPU draws everything
    case WM_COMMAND:        if (display.HandleCommand(LOWORD(wParam))) return true; return false;
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:        if (display.HandleKey(wParam, lParam)) return true; return false;   // F11 / Alt+Enter
    }
    return false;
}

// ---- startup: your wWinMain, adapted ----
int GameApp::Run(HINSTANCE hInst, int nCmdShow) {
    hInstance = hInst;
    platform::DisplayManager::EnableDpiAwareness();                    // must precede any window

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    Gdiplus::GdiplusStartup(&m_gdiplusToken, &gdiplusStartupInput, NULL);
    m_gdiplusStarted = true;
    if (FAILED(CoInitialize(NULL))) {
        MessageBox(NULL, L"COM Initialization Failed.", L"Error", MB_OK | MB_ICONERROR);
        return -1;
    }

    ShowSplashScreen(hInst);
    LoadSettings();
    display.LoadConfig((SettingsPath() + L".display.ini").c_str());     // [Display] resolution / window mode
    ForceDarkMode_Process();

    if (DialogBoxParam(hInst, MAKEINTRESOURCE(IDD_NEWGAMEDLG), NULL, NewGameDialogProc, 0) != IDOK) {
        CoUninitialize();
        return 0;                                                       // exit gracefully if the dialog was cancelled
    }

    if (selectedTableColor == pool::CUSTOM) TABLE_COLOR = g_customTableColor;
    else TABLE_COLOR = pool::tableColorValues[selectedTableColor];
    isPlayer2AI = (gameMode == pool::HUMAN_VS_AI);
    if (g_isDemoMode) { player1Info.name = g_ai1Name; player2Info.name = g_aiName; }
    else {
        player1Info.name = g_player1Name;
        player2Info.name = isPlayer2AI ? g_aiName : g_player2Name;
    }

    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"BLISS_GameEngine";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = nullptr;                                         // the D3D renderer paints the whole client area
    wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_ICON1));
    if (!RegisterClass(&wc)) {
        MessageBox(NULL, L"Window Registration Failed.", L"Error", MB_OK | MB_ICONERROR);
        CoUninitialize();
        return -1;
    }

    const DWORD dwStyle = display.WindowedStyle();                      // resizable now (was a fixed-size window)
    RECT rcWindow = { 0, 0, display.Config().windowW, display.Config().windowH };
    AdjustWindowRect(&rcWindow, dwStyle, TRUE);                         // TRUE because the window has a menu
    const int windowWidth = rcWindow.right - rcWindow.left, windowHeight = rcWindow.bottom - rcWindow.top;
    const int windowX = (GetSystemMetrics(SM_CXSCREEN) - windowWidth) / 2, windowY = (GetSystemMetrics(SM_CYSCREEN) - windowHeight) / 2;
    hwndMain = CreateWindowEx(0, L"BLISS_GameEngine", L"Midnight Pool 4", dwStyle, windowX, windowY, windowWidth, windowHeight, NULL, NULL, hInst, NULL);
    if (!hwndMain) {
        MessageBox(NULL, L"Window Creation Failed.", L"Error", MB_OK | MB_ICONERROR);
        CoUninitialize();
        return -1;
    }

    BOOL useDarkMode = TRUE;
    DwmSetWindowAttribute(hwndMain, 20, &useDarkMode, sizeof(useDarkMode));
    HMODULE hUxtheme = GetModuleHandle(L"uxtheme.dll");
    if (hUxtheme) {
        typedef int (WINAPI* fnSetPreferredAppMode)(int);               // ordinal 135
        auto SetPreferredAppMode = (fnSetPreferredAppMode)GetProcAddress(hUxtheme, MAKEINTRESOURCEA(135));
        if (SetPreferredAppMode) SetPreferredAppMode(2);
    }
    SetWindowTheme(hwndMain, L"DarkMode_Explorer", NULL);
    SetWindowPos(hwndMain, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    // ---- Direct3D 11 renderer (replaces CreateDeviceResources / Direct2D) ----
    RECT rc; GetClientRect(hwndMain, &rc);
    if (!renderer.Initialize(hwndMain, rc.right, rc.bottom, display.Config().vsync, display.Config().msaa)) {
        MessageBox(NULL, L"Failed to create the Direct3D 11 device.", L"Error", MB_OK | MB_ICONERROR);
        DestroyWindow(hwndMain);
        CoUninitialize();
        return -1;
    }
    renderer.SetLogicalSize(1024.f, 700.f);                             // the game keeps its native layout; the renderer scales it
    for (int i = 0; i < 24; ++i) env.SetSpriteTexture(i, renderer.LoadTextureFromResource(IDB_SPRITE_01 + i, L"PNG"));

    HMENU bar = GetMenu(hwndMain);
    display.Attach(hwndMain, &renderer, bar, bar ? std::max(0, GetMenuItemCount(bar) - 1) : -1);   // "Display" menu, before Help

    // menu check marks (as in the original)
    if (HMENU hCurrentMenu = GetMenu(hwndMain)) {
        CheckMenuItem(hCurrentMenu, ID_GAME_MUTESOUNDFX, g_soundEffectsMuted ? MF_CHECKED : MF_UNCHECKED);
        CheckMenuItem(hCurrentMenu, ID_GAME_MUTEMUSIC, isMusicPlaying.load() ? MF_UNCHECKED : MF_CHECKED);
        CheckMenuItem(hCurrentMenu, ID_GAME_CHEATMODE, cheatModeEnabled ? MF_CHECKED : MF_UNCHECKED);
        CheckMenuItem(hCurrentMenu, ID_GAME_DEBUGMODE, g_debugMode ? MF_CHECKED : MF_UNCHECKED);
        CheckMenuItem(hCurrentMenu, ID_GAME_TRACEPATHS, g_tracePaths ? MF_CHECKED : MF_UNCHECKED);
        CheckMenuItem(hCurrentMenu, ID_GAME_NINEBALLTRACKING, g_nineBallTracking ? MF_CHECKED : MF_UNCHECKED);
        EnableMenuItem(hCurrentMenu, ID_GAME_NINEBALLTRACKING, MF_BYCOMMAND | ((currentGameType == pool::NINE_BALL) ? MF_ENABLED : MF_GRAYED));
        int colorID = ID_TABLECOLOR_INDIGO;
        switch (selectedTableColor) {
        case pool::TAN: colorID = ID_TABLECOLOR_TAN; break;           case pool::TEAL: colorID = ID_TABLECOLOR_TEAL; break;
        case pool::GREEN: colorID = ID_TABLECOLOR_GREEN; break;       case pool::RED: colorID = ID_TABLECOLOR_RED; break;
        case pool::VIOLET: colorID = ID_TABLECOLOR_VIOLET; break;     case pool::GRAY: colorID = ID_TABLECOLOR_GRAY; break;
        case pool::FOREST_GREEN: colorID = ID_TABLECOLOR_FORESTGREEN; break; case pool::CUSTOM: colorID = ID_TABLECOLOR_CUSTOM; break;
        default: break;
        }
        CheckMenuRadioItem(hCurrentMenu, ID_TABLECOLOR_INDIGO, ID_TABLECOLOR_FORESTGREEN, colorID, MF_BYCOMMAND);
    }

    UpdateWindowTitle();
    audio.SetModule(hInst);
    InitGame();                                                         // initialise game state AFTER resources are ready & mode is set
    Sleep(500);
    if (HMENU hCurrentMenu = GetMenu(hwndMain)) CheckMenuItem(hCurrentMenu, ID_GAME_MUTEMUSIC, MF_UNCHECKED);
    StartMidi(hwndMain, IDR_MID_BGMUSIC);                               // extract and play the embedded MIDI

    display.Apply();                                                    // saved window mode / size / scaling / vsync / MSAA
    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);
    SetTimer(hwndMain, ID_DELAYED_RACK_TIMER, 400, NULL);
    if (!SetTimer(hwndMain, ID_TIMER, 1000 / pool::TARGET_FPS, NULL)) {
        MessageBox(NULL, L"Could not SetTimer().", L"Error", MB_OK | MB_ICONERROR);
        DestroyWindow(hwndMain);
        CoUninitialize();
        return -1;
    }

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    display.Shutdown();
    net.Disconnect();
    audio.StopMusic();
    audio.Shutdown();
    renderer.Shutdown();
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}

} // namespace app

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    return app::TheApp().Run(hInstance, nCmdShow);
}
