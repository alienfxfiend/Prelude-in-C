// =============================================================================
//  SceneRenderer.cpp - ported from your V76 drawing code (DrawScene).
//  Function bodies are the original text; only Direct2D types/calls were renamed onto the gx adapter (Canvas.h).
// =============================================================================
#include "Renderers.h"
#include "RenderUtil.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace render {
using namespace pool;
using std::clamp;

SceneRenderer::SceneRenderer(RenderEnv& e)
    : RenderBase(e), background(e), tableR(e), ballR(e), cue(e), aim(e), hud(e) {}

void SceneRenderer::Render(gfx::IDrawContext& ctx) {
    env_.TABLE_COLOR = (env_.app.selectedTableColor == pool::CUSTOM) ? env_.app.customTableColor : pool::tableColorValues[env_.app.selectedTableColor];
    gx::Canvas canvas(ctx);
    DrawScene(&canvas);
}

void SceneRenderer::DrawScene(gx::Canvas* pRT) {
    if (!pRT) return;

    // [+] FIX: Render the dynamic cyberpunk animated underground club background
    background.DrawCyberpunkBackground(pRT);

    //pRT->Clear(gx::ColorF(gx::ColorF::LightGray)); // Background color
    // Set background color to #ffffcd (RGB: 255, 255, 205)
    //pRT->Clear(gx::ColorF(0.3686f, 0.5333f, 0.3882f)); // Clear with light yellow background NEWCOLOR 1.0f, 1.0f, 0.803f => (0.3686f, 0.5333f, 0.3882f) newundo
    //pRT->Clear(gx::ColorF(1.0f, 1.0f, 0.803f)); // Clear with light yellow background NEWCOLOR 1.0f, 1.0f, 0.803f => (0.3686f, 0.5333f, 0.3882f)

    tableR.DrawTable(pRT, pFactory);
    // [+] MOVED & UPDATED: Draw trails ON THE FELT, passing pFactory
    ballR.DrawBallTrails(pRT, pFactory);
    hud.DrawPocketSelectionIndicator(pRT); // Draw arrow over selected/called pocket
    ballR.DrawBalls(pRT);
    // Draw the cue stick right before/after drawing balls:
    cue.DrawCueStick(pRT);
    aim.DrawAimingAids(pRT); // Includes cue stick if aiming
    hud.DrawUI(pRT);
    hud.DrawPowerMeter(pRT);
    hud.DrawSpinIndicator(pRT);
    // [+] NEW: Large centred English popup overlay.  Visible while the
// linger counter is > 0.  Active drag keeps it pinned to 9999; a
// single click sets it to ~90 frames (~1.5s) on release; right-click
// on the spin indicator or starting a new game zeroes it.
    if (g_spinPopupLingerCounter > 0 && !isSettingEnglish) {
        g_spinPopupLingerCounter--;
    }
    if (g_spinPopupLingerCounter > 0) hud.DrawSpinPopup(pRT);
    hud.DrawPocketedBallsIndicator(pRT);
    hud.DrawBallInHandIndicator(pRT); // Draw cue ball ghost if placing

     // Draw Game Over Message
    if (currentGameState == GAME_OVER && pTextFormat) {
        gx::SolidBrush* pBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pBrush);
        if (pBrush) {
            gfx::Rect layoutRect = gx::RectF(TABLE_LEFT, TABLE_TOP + TABLE_HEIGHT / 2 - 30, TABLE_RIGHT, TABLE_TOP + TABLE_HEIGHT / 2 + 30);
            pRT->DrawText(
                gameOverMessage.c_str(),
                (uint32_t)gameOverMessage.length(),
                pTextFormat, // Use large format maybe?
                &layoutRect,
                pBrush
            );
            gx::SafeRelease(&pBrush);
        }
    }

}

} // namespace render
