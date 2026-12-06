// =============================================================================
//  CueRenderer.cpp - ported from your V76 drawing code (DrawCueStick).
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

void CueRenderer::DrawCueStick(gx::Canvas* pRT)
{
    // --- Logic to determine if the cue stick should be visible ---
    bool shouldDrawStick = false;
    if (aiIsDisplayingAim) {
        shouldDrawStick = true;
    }
    else if (currentPlayer == 1 || !isPlayer2AI) {
        switch (currentGameState) {
        case AIMING:
        case BREAKING:
        case PLAYER1_TURN:
        case PLAYER2_TURN:
        case CHOOSING_POCKET_P1:
        case CHOOSING_POCKET_P2:
            shouldDrawStick = true;
            break;
        }
    }
    if (!shouldDrawStick) return;

    Ball* cue = GetCueBall();
    if (!cue) return;

    // [+] FIX: Adjusted Dimensions & Professional Graphics
    const float scale = 1.25f; // Scaled down to be more proportional to the table

    // Proportional Cue Stick Segments
    const float bumperLen = 12.0f * scale;
    const float buttLen = 110.0f * scale;
    const float jointLen = 4.0f * scale;
    const float shaftLen = 210.0f * scale;
    const float ferruleLen = 8.0f * scale;
    const float tipLen = 4.0f * scale;

    // Tapered Widths (Thickest at bumper, thinnest at tip)
    const float bumperW = 9.5f * scale;
    const float buttW = 9.0f * scale;
    const float jointW = 6.5f * scale;
    const float shaftW = 4.5f * scale;
    const float tipW = 4.5f * scale;

    float angleToDraw = cueAngle;
    float powerToDraw = shotPower;
    if (aiIsDisplayingAim) {
        angleToDraw = aiPlannedShotDetails.angle;
        powerToDraw = aiPlannedShotDetails.power;
    }

    float powerOffset = 0.0f;
    if ((isAiming || isDraggingStick) || aiIsDisplayingAim) {
        powerOffset = powerToDraw * 5.0f;
    }

    float theta = angleToDraw + PI;
    float cosT = cosf(theta);
    float sinT = sinf(theta);

    // Helper to pinpoint segment joints mathematically outward from the cue ball
    float currentDist = powerOffset + 5.0f; // 5.0f buffer prevents visual clipping with the ball

    auto getPt = [&](float dist) {
        return gx::Point2F(cue->x + cosT * dist, cue->y + sinT * dist);
    };

    // Calculate structural points
    gfx::Vec2 pTip = getPt(currentDist); currentDist += tipLen;
    gfx::Vec2 pFerrule = getPt(currentDist); currentDist += ferruleLen;
    gfx::Vec2 pShaft = getPt(currentDist); currentDist += shaftLen;
    gfx::Vec2 pJoint = getPt(currentDist); currentDist += jointLen;
    gfx::Vec2 pButt = getPt(currentDist); currentDist += buttLen;
    gfx::Vec2 pBumper = getPt(currentDist); currentDist += bumperLen;
    gfx::Vec2 pBase = getPt(currentDist);

    // Initialize sophisticated color brushes
    gx::SolidBrush* pBumperBrush = nullptr;
    gx::SolidBrush* pButtBrush = nullptr;
    gx::SolidBrush* pJointBrush = nullptr;
    gx::SolidBrush* pShaftBrush = nullptr;
    gx::SolidBrush* pFerruleBrush = nullptr;
    gx::SolidBrush* pTipBrush = nullptr;

    pRT->CreateSolidColorBrush(gx::ColorF(0.08f, 0.08f, 0.08f), &pBumperBrush);     // Dark rubber
    pRT->CreateSolidColorBrush(gx::ColorF(0.25f, 0.08f, 0.05f), &pButtBrush);       // Elegant Mahogany
    pRT->CreateSolidColorBrush(gx::ColorF(0.75f, 0.78f, 0.82f), &pJointBrush);       // Silver metallic collar
    pRT->CreateSolidColorBrush(gx::ColorF(0.96f, 0.88f, 0.65f), &pShaftBrush);       // Smooth maple wood
    pRT->CreateSolidColorBrush(gx::ColorF(0.98f, 0.98f, 0.95f), &pFerruleBrush);     // Ivory white
    pRT->CreateSolidColorBrush(gx::ColorF(0.12f, 0.45f, 0.85f), &pTipBrush);         // Master chalk blue

    // Sophisticated tapered polygon builder
    auto buildRect = [&](gfx::Vec2 p1, gfx::Vec2 p2, float w1, float w2) {
        gfx::Vec2 perp = { -sinT * 0.5f, cosT * 0.5f };
        gfx::Vec2 perp1 = { perp.x * w1, perp.y * w1 };
        gfx::Vec2 perp2 = { perp.x * w2, perp.y * w2 };

        gfx::Vec2 a = { p1.x + perp1.x, p1.y + perp1.y };
        gfx::Vec2 b = { p2.x + perp2.x, p2.y + perp2.y };
        gfx::Vec2 c = { p2.x - perp2.x, p2.y - perp2.y };
        gfx::Vec2 d = { p1.x - perp1.x, p1.y - perp1.y };

        gx::PathGeometry* geom = nullptr;
        if (gx::Succeeded(pFactory->CreatePathGeometry(&geom))) {
            gx::GeometrySink* sink = nullptr;
            if (gx::Succeeded(geom->Open(&sink))) {
                sink->BeginFigure(a, gx::FIGURE_BEGIN_FILLED);
                sink->AddLine(b);
                sink->AddLine(c);
                sink->AddLine(d);
                sink->EndFigure(gx::FIGURE_END_CLOSED);
                sink->Close();
            }
            gx::SafeRelease(&sink);
        }
        return geom;
    };

    // [+] FIX: Prominent, High-Fidelity Outerglow Dropshadow
    {
        gx::SolidBrush* pCueShadowBrush = nullptr;
        // Deep dense black with elevated alpha to stand out beautifully against any table color
        pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.65f), &pCueShadowBrush);
        if (pCueShadowBrush) {
            const float shadowOffsetX = 6.0f;
            const float shadowOffsetY = 7.0f;
            const float shadowSpread = 2.0f; // Expanding geometry width simulates soft blur 

            auto offsetPt = [&](gfx::Vec2 p) { return gx::Point2F(p.x + shadowOffsetX, p.y + shadowOffsetY); };

            auto drawShadow = [&](gfx::Vec2 p1, gfx::Vec2 p2, float w1, float w2) {
                auto geom = buildRect(offsetPt(p1), offsetPt(p2), w1 + shadowSpread, w2 + shadowSpread);
                if (geom) { pRT->FillGeometry(geom, pCueShadowBrush); gx::SafeRelease(&geom); }
            };

            // Draw shadow underlying all segments seamlessly
            drawShadow(pTip, pFerrule, tipW, tipW);
            drawShadow(pFerrule, pShaft, tipW, shaftW);
            drawShadow(pShaft, pJoint, shaftW, jointW);
            drawShadow(pJoint, pButt, jointW, buttW);
            drawShadow(pButt, pBumper, buttW, bumperW);
            drawShadow(pBumper, pBase, bumperW, bumperW);
        }
        gx::SafeRelease(&pCueShadowBrush);
    }

    // Render the physical segments on top of the shadow
    auto drawSegment = [&](gfx::Vec2 p1, gfx::Vec2 p2, float w1, float w2, gx::SolidBrush* brush) {
        if (!brush) return;
        auto geom = buildRect(p1, p2, w1, w2);
        if (geom) { pRT->FillGeometry(geom, brush); gx::SafeRelease(&geom); }
    };

    drawSegment(pTip, pFerrule, tipW, tipW, pTipBrush);
    drawSegment(pFerrule, pShaft, tipW, shaftW, pFerruleBrush);
    drawSegment(pShaft, pJoint, shaftW, jointW, pShaftBrush);
    drawSegment(pJoint, pButt, jointW, buttW, pJointBrush);
    drawSegment(pButt, pBumper, buttW, bumperW, pButtBrush);
    drawSegment(pBumper, pBase, bumperW, bumperW, pBumperBrush);

    gx::SafeRelease(&pBumperBrush);
    gx::SafeRelease(&pButtBrush);
    gx::SafeRelease(&pJointBrush);
    gx::SafeRelease(&pShaftBrush);
    gx::SafeRelease(&pFerruleBrush);
    gx::SafeRelease(&pTipBrush);
}

} // namespace render
