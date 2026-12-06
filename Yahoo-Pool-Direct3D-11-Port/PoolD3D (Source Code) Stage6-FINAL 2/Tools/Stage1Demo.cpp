// =============================================================================
//  Stage1Demo.cpp - end-to-end test of the new D3D11 renderer + resolution UI,
//  using YOUR real resources (icon, 24 PNG sprites, splash BMP) and the same
//  1024 x 700 logical layout / table constants as the game.
//
//  What to try:  Display menu (windowed sizes, fullscreen resolutions, scaling,
//  MSAA, VSync), Display Settings dialog, F11 / Alt+Enter, resize the window by
//  dragging, move between monitors.  The red crosshair follows the mouse using
//  renderer.WindowToLogical() - it must stay exactly under the cursor at every size.
// =============================================================================
#include "Gfx/Renderer.h"
#include "Platform/DisplayManager.h"
#include "resource.h"            // from Resources/ - your original IDs (IDI_ICON1, IDB_SPRITE_xx, ...)
#include <cstdio>
#include <cmath>

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using namespace gfx;

enum { ID_APP_EXIT = 41001 };

static Renderer                 g_r;
static platform::DisplayManager g_display;
static HWND                     g_hwnd = nullptr;
static std::shared_ptr<Texture> g_sprites[24];
static std::shared_ptr<Texture> g_splash;
static double                   g_fps = 0.0;
static Vec2                     g_mouseWin = { -1, -1 };      // client pixels

// ---- your game's layout constants (logical space) --------------------------------
static const float TABLE_LEFT = 80.f, TABLE_TOP = 125.f, TABLE_WIDTH = 840.f, TABLE_HEIGHT = 420.f;
static const float BALL_RADIUS = 10.f, RAIL = 20.f;

static Color Mul(const Color& c, float f) { return Color(std::min(1.f, c.r * f), std::min(1.f, c.g * f), std::min(1.f, c.b * f), c.a); }

static void DrawBall(Vec2 c, float R, Color base, int number, bool stripe, const TextFormat& nf) {
    g_r.FillEllipse({ c.x + R * 0.12f, c.y + R * 0.18f }, R * 1.05f, R,
        Paint::RadialGradient({ c.x + R * 0.12f, c.y + R * 0.18f }, { 0, 0 }, R * 1.2f, R * 1.2f,
            { { 0.f, Color(0, 0, 0, 0.55f) }, { 0.8f, Color(0, 0, 0, 0.25f) }, { 1.f, Color(0, 0, 0, 0) } }));
    Paint body = Paint::RadialGradient(c, { -R * 0.35f, -R * 0.4f }, R, R, { { 0.f, Mul(base, 1.6f) }, { 0.55f, base }, { 1.f, Mul(base, 0.35f) } });
    Paint white = Paint::RadialGradient(c, { -R * 0.35f, -R * 0.4f }, R, R, { { 0.f, Color(1, 1, 1) }, { 0.6f, Color(0.92f, 0.92f, 0.9f) }, { 1.f, Color(0.45f, 0.45f, 0.45f) } });
    if (stripe) {
        g_r.FillEllipse(c, R, R, white);
        g_r.PushClip(Rect(c.x - R, c.y - R * 0.5f, c.x + R, c.y + R * 0.5f));
        g_r.FillEllipse(c, R, R, body);
        g_r.PopClip();
    } else g_r.FillEllipse(c, R, R, body);
    if (number > 0) {
        g_r.FillEllipse(c, R * 0.45f, R * 0.45f, Color(1, 1, 1));
        g_r.DrawText(std::to_wstring(number), nf, Rect(c.x - R, c.y - R, c.x + R, c.y + R), Color(0, 0, 0));
    }
    g_r.FillEllipse({ c.x - R * 0.32f, c.y - R * 0.38f }, R * 0.28f, R * 0.17f,
        Paint::RadialGradient({ c.x - R * 0.32f, c.y - R * 0.38f }, { 0, 0 }, R * 0.28f, R * 0.17f, { { 0.f, Color(1, 1, 1, 0.9f) }, { 1.f, Color(1, 1, 1, 0) } }));
}

static void Render(float t) {
    if (!g_r.BeginFrame()) return;
    const float LW = g_r.LogicalWidth(), LH = g_r.LogicalHeight();
    const Rect vis = g_r.VisibleLogicalRect();                 // whole window in logical units (includes the bars)

    // Background fills the ENTIRE window (SetClipToCanvas(false)), so there are no black bars at odd aspect ratios.
    g_r.FillRect(vis, Paint::LinearGradient({ 0, vis.top }, { 0, vis.bottom },
        { { 0.f, Color::FromRGB(0x1b2a4a) }, { 1.f, Color::FromRGB(0x0a0f1c) } }));
    // faint grid that extends to the window edges
    for (float x = std::floor(vis.left / 64.f) * 64.f; x < vis.right; x += 64.f) g_r.DrawLine({ x, vis.top }, { x, vis.bottom }, Color(1, 1, 1, 0.04f), 1.f);
    for (float y = std::floor(vis.top / 64.f) * 64.f; y < vis.bottom; y += 64.f) g_r.DrawLine({ vis.left, y }, { vis.right, y }, Color(1, 1, 1, 0.04f), 1.f);
    g_r.DrawRect(Rect(0.5f, 0.5f, LW - 0.5f, LH - 0.5f), Color(1, 1, 1, 0.18f), 1.f);     // outline of the 1024x700 canvas

    // ---- table (same constants as the game) ----
    Rect table(TABLE_LEFT, TABLE_TOP, TABLE_LEFT + TABLE_WIDTH, TABLE_TOP + TABLE_HEIGHT);
    g_r.FillRoundedRect(Rect(table.left - RAIL, table.top - RAIL, table.right + RAIL, table.bottom + RAIL), 22, 22,
        Paint::LinearGradient({ table.left, table.top }, { table.right, table.bottom },
            { { 0.f, Color::FromRGB(0x7a4b25) }, { 0.5f, Color::FromRGB(0x4a2a12) }, { 1.f, Color::FromRGB(0x6b4020) } }));
    g_r.FillRect(table, Paint::RadialGradient(table.Center(), { 0, 0 }, table.Width() * 0.6f, table.Height() * 0.7f,
        { { 0.f, Color::FromRGB(0x1f8a4c) }, { 1.f, Color::FromRGB(0x0d4a28) } }));
    const Vec2 pockets[6] = { { table.left, table.top }, { table.Center().x, table.top }, { table.right, table.top },
                              { table.left, table.bottom }, { table.Center().x, table.bottom }, { table.right, table.bottom } };
    for (const Vec2& p : pockets) {
        Path ring; ring.AddEllipse(p, 24, 24); ring.AddEllipse(p, 16, 16);
        g_r.FillPath(ring, Color::FromRGB(0xc0a060), FillRule::EvenOdd);
        g_r.FillEllipse(p, 16, 16, Color(0, 0, 0));
    }

    TextFormat nf; nf.size = 9; nf.bold = true; nf.textAlign = TextAlign::Center; nf.paraAlign = ParaAlign::Center; nf.wrap = false;
    const Color cols[] = { Color::FromRGB(0xf2c200), Color::FromRGB(0x1450c8), Color::FromRGB(0xd22020), Color::FromRGB(0x5a1e8c),
                           Color::FromRGB(0xf07820), Color::FromRGB(0x1e8c3c), Color::FromRGB(0x8c1e1e), Color::FromRGB(0x151515) };
    Vec2 cue(table.left + table.Width() * 0.28f, table.Center().y);
    float rx = table.left + table.Width() * 0.65f;
    for (int i = 0; i < 8; ++i) {
        int col = i / 3, row = i % 3;
        DrawBall({ rx + col * BALL_RADIUS * 1.75f, table.Center().y + (row - 1) * BALL_RADIUS * 2.05f + col * BALL_RADIUS }, BALL_RADIUS, cols[i], i + 1, i == 1 || i == 4, nf);
    }
    DrawBall(cue, BALL_RADIUS, Color(0.96f, 0.96f, 0.9f), 0, false, nf);

    float ang = 0.12f * std::sin(t);
    Vec2 tip(cue.x + std::cos(ang) * 330.f, cue.y + std::sin(ang) * 330.f);
    StrokeStyle aim = StrokeStyle::Dashed(); aim.dashCap = aim.startCap = aim.endCap = CapStyle::Round;
    g_r.DrawLine(cue, tip, Color(1, 1, 1, 0.8f), 2.f, &aim);
    g_r.DrawEllipse(tip, BALL_RADIUS, BALL_RADIUS, Color(1, 1, 1, 0.8f), 1.5f);
    Matrix3x2 old = g_r.GetTransform();
    g_r.SetTransform(Matrix3x2::Rotation(ang * 180.f / kPi, cue) * old);
    g_r.FillRoundedRect(Rect(cue.x - 340, cue.y - 3.f, cue.x - 14, cue.y + 3.f), 3, 3,
        Paint::LinearGradient({ cue.x - 340, 0 }, { cue.x - 14, 0 }, { { 0.f, Color::FromRGB(0x2b1a0e) }, { 0.7f, Color::FromRGB(0xd9a066) }, { 1.f, Color::FromRGB(0xf5e1c0) } }));
    g_r.SetTransform(old);

    // ---- your 24 real character sprites (PNG resources), nearest-neighbour so the pixel art stays crisp ----
    for (int i = 0; i < 24; ++i) {
        if (!g_sprites[i]) continue;
        float sx = 140.f + (i % 12) * 62.f, sy = 585.f + (i / 12) * 52.f;
        g_r.FillRoundedRect(Rect(sx - 4, sy - 4, sx + 63 + 4 - 8, sy + 51 + 4 - 8), 5, 5, Color(0, 0, 0, 0.35f));
        g_r.DrawBitmap(*g_sprites[i], Rect(sx, sy, sx + 54, sy + 43.f), 1.f, nullptr, BitmapFilter::Nearest);
    }

    TextFormat title; title.family = L"Impact"; title.size = 44; title.paraAlign = ParaAlign::Center; title.wrap = false;
    g_r.DrawText(L"YAHOO 8-BALL  -  D3D11", title, Rect(80, 28, 700, 100), Color::FromRGB(0xffd54a));
    if (g_splash) g_r.DrawBitmap(*g_splash, Rect(740, 20, 740 + 150, 20 + 112.5f), 1.f);   // splash BMP resource, smooth filter

    // ---- HUD ----
    TextFormat hud; hud.size = 12; hud.wrap = false;
    const ViewLayout& v = g_r.View();
    const char* modes[] = { "Windowed", "Borderless fullscreen", "Fullscreen" };
    wchar_t buf[256];
    Vec2 ml = g_r.WindowToLogical(g_mouseWin);
    swprintf(buf, 256, L"%S | window %dx%d | scale %.3fx%.3f | canvas %.0f,%.0f %.0fx%.0f | MSAA %dx | mouse logical %.1f, %.1f",
             modes[int(g_display.Config().mode)], v.physW, v.physH, v.scaleX, v.scaleY, v.viewport.left, v.viewport.top,
             v.viewport.Width(), v.viewport.Height(), g_r.MsaaSamples(), ml.x, ml.y);
    g_r.DrawText(buf, hud, Rect(vis.left + 8, vis.top + 6, vis.right, vis.top + 26), Color(0.7f, 1.f, 0.7f));
    if (g_display.Config().showFps) {
        const FrameStats& s = g_r.Stats();
        swprintf(buf, 256, L"%.0f FPS | %d draw calls | %d verts | %d stencil fills", g_fps, s.drawCalls, s.vertices, s.stencilFills);
        g_r.DrawText(buf, hud, Rect(vis.left + 8, vis.top + 26, vis.right, vis.top + 46), Color(1.f, 0.9f, 0.5f));
    }
    TextFormat tip2; tip2.size = 12; tip2.textAlign = TextAlign::Trailing; tip2.wrap = false;
    g_r.DrawText(L"F11 / Alt+Enter: fullscreen   |   Display menu: resolutions, scaling, MSAA   |   Esc: quit", tip2,
                 Rect(vis.left, vis.bottom - 22, vis.right - 8, vis.bottom), Color(1, 1, 1, 0.6f));

    // mouse crosshair, placed in LOGICAL space (proves WindowToLogical is exact)
    if (g_mouseWin.x >= 0) {
        g_r.DrawLine({ ml.x - 10, ml.y }, { ml.x + 10, ml.y }, Color(1, 0.2f, 0.2f, 0.9f), 1.f);
        g_r.DrawLine({ ml.x, ml.y - 10 }, { ml.x, ml.y + 10 }, Color(1, 0.2f, 0.2f, 0.9f), 1.f);
    }

    HRESULT hr = g_r.EndFrame();
    if (g_r.IsDeviceLost()) { g_r.Recover(); g_display.Apply(); }
    else if (FAILED(hr)) OutputDebugStringW(L"Present failed\n");
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE:         g_display.OnSize(LOWORD(l), HIWORD(l), w == SIZE_MINIMIZED); return 0;
    case WM_GETMINMAXINFO:g_display.OnGetMinMaxInfo(reinterpret_cast<MINMAXINFO*>(l)); return 0;
    case WM_DPICHANGED:   g_display.OnDpiChanged(w, l); return 0;
    case WM_ACTIVATEAPP:  g_display.OnActivateApp(w != FALSE); return 0;
    case WM_INITMENUPOPUP:g_display.UpdateMenuChecks(); break;
    case WM_ERASEBKGND:   return 1;
    case WM_MOUSEMOVE:    g_mouseWin = Vec2(float(short(LOWORD(l))), float(short(HIWORD(l)))); return 0;
    case WM_MOUSELEAVE:   g_mouseWin = Vec2(-1, -1); return 0;
    case WM_COMMAND:
        if (g_display.HandleCommand(LOWORD(w))) return 0;
        if (LOWORD(w) == ID_APP_EXIT) DestroyWindow(h);
        return 0;
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
        if (g_display.HandleKey(w, l)) return 0;
        if (m == WM_KEYDOWN && w == VK_ESCAPE) DestroyWindow(h);
        break;
    case WM_DESTROY:      g_display.Shutdown(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    platform::DisplayManager::EnableDpiAwareness();                 // must precede any window

    wchar_t ini[MAX_PATH]; GetModuleFileNameW(nullptr, ini, MAX_PATH);
    wchar_t* slash = wcsrchr(ini, L'\\'); if (slash) wcscpy_s(slash + 1, ini + MAX_PATH - slash - 1, L"PoolGame.ini");
    g_display.LoadConfig(ini);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_ICON1));       // your 8-ball icon
    wc.lpszClassName = L"PoolD3DStage1";
    RegisterClassW(&wc);

    HMENU bar = CreateMenu(), file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, ID_APP_EXIT, L"E&xit\tEsc");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"&File");

    RECT rc = { 0, 0, g_display.Config().windowW, g_display.Config().windowH };
    AdjustWindowRectEx(&rc, g_display.WindowedStyle(), TRUE, 0);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, L"Yahoo 8-Ball Pool - Direct3D 11 (Stage 1)", g_display.WindowedStyle(),
                             CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, nullptr, bar, hInst, nullptr);
    RECT cr; GetClientRect(g_hwnd, &cr);
    if (!g_r.Initialize(g_hwnd, cr.right, cr.bottom, g_display.Config().vsync, g_display.Config().msaa)) {
        MessageBoxW(nullptr, L"Could not create the Direct3D 11 device.", L"Error", MB_ICONERROR);
        return 1;
    }
    g_r.SetLogicalSize(1024.f, 700.f);                              // the game's native layout
    g_r.SetBarColor(Color(0.f, 0.f, 0.f, 1.f));
    g_r.SetClipToCanvas(false);                                     // let the background fill the bars

    for (int i = 0; i < 24; ++i) g_sprites[i] = g_r.LoadTextureFromResource(IDB_SPRITE_01 + i, L"PNG");
    g_splash = g_r.LoadTextureFromResource(IDB_SPLASH_IMG, L"BMP");

    g_display.Attach(g_hwnd, &g_r, bar);                            // builds the Display menu
    g_display.Apply();                                              // restores the saved window mode / size
    ShowWindow(g_hwnd, SW_SHOW);

    LARGE_INTEGER f, t0, last; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0); last = t0;
    MSG msg = {};
    while (msg.message != WM_QUIT) {
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); continue; }
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        double dt = double(now.QuadPart - last.QuadPart) / double(f.QuadPart); last = now;
        if (dt > 0) g_fps = g_fps * 0.9 + (1.0 / dt) * 0.1;
        Render(float(double(now.QuadPart - t0.QuadPart) / double(f.QuadPart)));
    }
    g_r.Shutdown();
    return int(msg.wParam);
}
