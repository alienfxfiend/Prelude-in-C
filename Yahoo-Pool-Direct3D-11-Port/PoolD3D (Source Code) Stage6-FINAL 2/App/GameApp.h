// =============================================================================
//  GameApp.h - the application: owns every subsystem and runs the window / message loop.
//  Replaces wWinMain + the file-scope globals of your V76 source.
// =============================================================================
#pragma once
#include "AppCommon.h"
#include "../AI/AIPlayer.h"
#include "../Audio/AudioEngine.h"
#include "../Core/GameController.h"
#include "../Core/Settings.h"
#include "../Gfx/Renderer.h"
#include "../Net/NetSession.h"
#include "../Net/UdpTransport.h"
#include "../Platform/DisplayManager.h"
#include "../Render/Renderers.h"

namespace app {

class GameApp {
public:
    GameApp();
    ~GameApp();
    GameApp(const GameApp&) = delete;
    GameApp& operator=(const GameApp&) = delete;

    int  Run(HINSTANCE hInstance, int nCmdShow);        // was wWinMain

    // ---- called by the (ported) window procedure ----
    void RenderFrame();                                 // was OnPaint()
    bool PreHandle(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result);   // resolution UI, DPI, activation
    int  MouseX(LPARAM lParam) const;                   // client pixels -> LOGICAL coordinates (any window size)
    int  MouseY(LPARAM lParam) const;

    // ---- settings file ----
    void SaveSettings();
    void LoadSettings();
    std::wstring SettingsPath() const;

    // ---- subsystems (public: the ported code reaches them through AppGlobals.h) ----
    pool::GameController game;
    pool::AppSettings    settings;
    pool::AIPlayer       ai;
    render::RenderEnv    env;
    render::SceneRenderer scene;
    audio::AudioEngine   audio;
    net::NetSession      net;
    platform::DisplayManager display;
    gfx::Renderer        renderer;
    HWND      hwnd = nullptr;
    HINSTANCE hInstance = nullptr;
    std::wstring netPassword = L"pool";
    int          netPort = net::kDefaultPort;

private:
    struct Events : pool::IGameEvents {                 // IGameEvents -> audio / stats / network
        explicit Events(GameApp& a) : app(a) {}
        void PlaySound(pool::GameSound s) override { app.audio.Play(s); }
        void OnStatsChanged() override { app.SaveSettings(); }
        void OnShotResolved() override { app.net.OnShotResolved(); }
        void OnLocalShot(float a, float p, float x, float y) override { app.net.OnLocalShot(a, p, x, y); }
        void OnHintsInvalidated() override { app.ai.InvalidateHints(); }
        void OnFrame() override { app.net.OnFrame(); }
        bool IsNetworkHost() override { return app.net.Role() == net::NR_HOST; }
        GameApp& app;
    } m_events{ *this };
    struct NetUI : net::INetObserver {                  // the original showed message boxes / invalidated the window
        explicit NetUI(GameApp& a) : app(a) {}
        void OnOpponentDisconnected() override { MessageBoxW(app.hwnd, L"Your opponent has disconnected.", L"Network", MB_OK | MB_ICONINFORMATION); }
        void OnConnectionLost() override { MessageBoxW(app.hwnd, L"Connection to the opponent was lost.", L"Network", MB_OK | MB_ICONWARNING); }
        void OnStateSynced() override { if (app.hwnd) InvalidateRect(app.hwnd, nullptr, FALSE); }
        GameApp& app;
    } m_netUI{ *this };
    LARGE_INTEGER m_lastFrame{};                        // frame-rate counter (Display > Show FPS)
    double m_fps = 0.0;
    bool m_gdiplusStarted = false;
    ULONG_PTR m_gdiplusToken = 0;
};

GameApp& TheApp();                                      // the one application object (window procedures need a global handle)

} // namespace app
