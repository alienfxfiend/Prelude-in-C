// =============================================================================
//  BallRenderer.cpp - ported from your V76 drawing code (DrawBallTrails, DrawBalls).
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

void BallRenderer::DrawBallTrails(gx::Canvas* pRT, gx::Factory* pFactory) {
    if (!g_tracePaths || !pRT || !pFactory) return;

    gx::SolidBrush* pTrailBrush = nullptr;
    gx::HR hr = pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White, 0.5f), &pTrailBrush);
    if (gx::Failed(hr)) return;

    // Helper Lambda to render a set of trails using Path Geometries
    auto RenderTrails = [&](const std::map<int, std::vector<gfx::Vec2>>& trails) {
        for (auto const& item : trails) {
            int ballId = item.first;
            const std::vector<gfx::Vec2>& points = item.second;

            // Need at least 2 points to draw a path
            if (points.size() < 2) continue;

            // Create a Path Geometry for this ball's trail
            gx::PathGeometry* pPathGeo = nullptr;
            hr = pFactory->CreatePathGeometry(&pPathGeo);
            if (gx::Succeeded(hr) && pPathGeo) {
                gx::GeometrySink* pSink = nullptr;
                hr = pPathGeo->Open(&pSink);
                if (gx::Succeeded(hr) && pSink) {
                    // Start at the first recorded point
                    pSink->BeginFigure(points[0], gx::FIGURE_BEGIN_HOLLOW);

                    // Add ALL subsequent points as a continuous polyline.
                    // This ensures sharp corners at rebounds (the "nooks and crannies").
                    pSink->AddLines(&points[1], (uint32_t)(points.size() - 1));

                    pSink->EndFigure(gx::FIGURE_END_OPEN);
                    pSink->Close();
                    gx::SafeRelease(&pSink);

                    // Set Color: Colored for object balls, White for Cue
                    gfx::Color ballColor = GetBallColor(ballId);
                    // Make it slightly transparent so it looks like a chalk mark
                    ballColor.a = (ballId == 0) ? 0.4f : 0.6f;
                    pTrailBrush->SetColor(ballColor);

                    // Draw the smooth geometry
                    pRT->DrawGeometry(pPathGeo, pTrailBrush, 1.5f); // 1.5f thickness
                }
                gx::SafeRelease(&pPathGeo);
            }
        }
    };

    // 1. Draw trails from the PREVIOUS shot (History)
    RenderTrails(g_lastShotTrails);

    // 2. Draw trails for the CURRENT moving shot (Real-Time)
    RenderTrails(g_tempShotTrails);

    gx::SafeRelease(&pTrailBrush);
}

void BallRenderer::DrawBalls(gx::Canvas* pRT)
{
    if (!pRT) return;

    // Create a single shadow brush outside the loop for performance
    gx::SolidBrush* pShadowBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.3f), &pShadowBrush); //0.35->0.7->0.4->0.3

    gx::SolidBrush* pStripeBrush = nullptr;    // white stripe
    gx::SolidBrush* pBorderBrush = nullptr;    // black ring
    gx::SolidBrush* pNumWhite = nullptr;       // white decal circle
    gx::SolidBrush* pNumBlack = nullptr;       // digit colour
    gx::SolidBrush* pMotionTrailBrush = nullptr; // [+] NEW: dark gray motion trail

    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pStripeBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pBorderBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White), &pNumWhite);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pNumBlack);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::DarkGray/*0.2f, 0.2f, 0.2f, 0.35f*/), &pMotionTrailBrush); // [+] NEW

    for (const Ball& b : balls)
    {
        if (b.isPocketed) continue;

        // ==================== MOTION TRAIL (Improved & Pronounced) ====================
        if (pMotionTrailBrush) {
            float speedSq = b.vx * b.vx + b.vy * b.vy;
            const float TRAIL_MIN_SPEED = 0.2f; // Almost instantly triggers on movement

            if (speedSq > TRAIL_MIN_SPEED * TRAIL_MIN_SPEED) {
                float speed = sqrtf(speedSq);
                float dirX = b.vx / speed;
                float dirY = b.vy / speed;

                // Ramps up to max opacity much faster (at a speed of 4.0 instead of 10.0)
                float speedFactor = (speed - TRAIL_MIN_SPEED) / 4.0f;
                if (speedFactor < 0.0f) speedFactor = 0.0f;
                if (speedFactor > 1.0f) speedFactor = 1.0f;

                // Create a brilliant white-ish trail heavily tinted with the ball's original color
                gfx::Color trailColor = (b.id == 0) ?
                    gx::ColorF(1.0f, 1.0f, 1.0f) :
                    gx::ColorF(0.85f + b.color.r * 0.15f, 0.85f + b.color.g * 0.15f, 0.85f + b.color.b * 0.15f);

                const int TRAIL_SEGMENTS = 12; // Dramatically longer trailing smear
                for (int t = 1; t <= TRAIL_SEGMENTS; ++t) {
                    float trailDist = t * (BALL_RADIUS * 0.55f); // Stretch the trail backwards

                    // High baseline opacity ensures it pops on dark/saturated felts like Blood Red (default=0.80 -> 0.30)
                    float alpha = 0.30f * speedFactor * (1.0f - (float)t / (TRAIL_SEGMENTS + 1));

                    trailColor.a = alpha;
                    pMotionTrailBrush->SetColor(trailColor);

                    // Gentler taper so the trail stays thick for longer
                    float trailRadius = BALL_RADIUS * (1.0f - 0.055f * t);

                    if (trailRadius > 0) {
                        gx::EllipseData trailEllipse = gx::Ellipse(
                            gx::Point2F(b.x - dirX * trailDist, b.y - dirY * trailDist),
                            trailRadius, trailRadius
                        );
                        pRT->FillEllipse(&trailEllipse, pMotionTrailBrush);
                    }
                }
            }
        }

        /*// [+] NEW: Dark gray motion trail for fast-moving balls
        if (pMotionTrailBrush) {
            float speedSq = b.vx * b.vx + b.vy * b.vy;
            const float TRAIL_MIN_SPEED = 1.5f; // units/frame before a trail appears
            if (speedSq > TRAIL_MIN_SPEED * TRAIL_MIN_SPEED) {
                float speed = sqrtf(speedSq);
                float dirX = b.vx / speed;
                float dirY = b.vy / speed;
                float speedFactor = std::clamp((speed - TRAIL_MIN_SPEED) / (MAX_SHOT_POWER - TRAIL_MIN_SPEED), 0.0f, 1.0f);

                const int TRAIL_SEGMENTS = 4;
                for (int t = 1; t <= TRAIL_SEGMENTS; ++t) {
                    float trailDist = t * (BALL_RADIUS * 0.55f);
                    float alpha = 0.30f * speedFactor * (1.0f - (float)t / (TRAIL_SEGMENTS + 1));
                    float trailRadius = BALL_RADIUS * (1.0f - 0.12f * t);
                    pMotionTrailBrush->SetOpacity(alpha);
                    gx::EllipseData trailEllipse = gx::Ellipse(
                        gx::Point2F(b.x - dirX * trailDist, b.y - dirY * trailDist),
                        trailRadius, trailRadius);
                    pRT->FillEllipse(&trailEllipse, pMotionTrailBrush);
                }
                pMotionTrailBrush->SetOpacity(1.0f);
            }
        }*/

        // --- ADD: Draw Ball Dropshadow ---
        // This is drawn *before* the ball and its rotation transform
        // so the shadow stays offset in world-space.
        /*if (pShadowBrush) {
            const float shadowOffsetX = 2.5f;
            const float shadowOffsetY = 3.5f;
            gx::EllipseData shadowEllipse = gx::Ellipse(
                gx::Point2F(b.x + shadowOffsetX, b.y + shadowOffsetY),
                BALL_RADIUS, BALL_RADIUS
            );
            pRT->FillEllipse(&shadowEllipse, pShadowBrush);
        }*/
        /*if (pShadowBrush) {
            // tweak these two values to control shadow spacing & softness visually
            const float shadowScale = 1.4f;         // <-- set x2 to double spread 2.0->1.3->1.4
            const float shadowOffsetX = 1.0f;// * shadowScale;    // moved a bit further 2.5->1.0
            const float shadowOffsetY = 1.0f;// * shadowScale;    // 3.5->1.0

            // enlarge ellipse radii by same scale -> bigger, more spread shadow
            gx::EllipseData shadowEllipse = gx::Ellipse(
                gx::Point2F(b.x + shadowOffsetX, b.y + shadowOffsetY),
                BALL_RADIUS * shadowScale, BALL_RADIUS * shadowScale
            );
            pRT->FillEllipse(&shadowEllipse, pShadowBrush);
        }*/
        {
            const float shadowScale = 2.0f;
            const float offsetX = 2.5f * shadowScale;
            const float offsetY = 3.5f * shadowScale;
            const float shadowRadius = BALL_RADIUS * shadowScale * 1.25f;

            gfx::GradientStop sgs[3];
            sgs[0].position = 0.0f;  sgs[0].color = gx::ColorF(0, 0, 0, 0.40f);
            sgs[1].position = 0.6f;  sgs[1].color = gx::ColorF(0, 0, 0, 0.20f);
            sgs[2].position = 1.0f;  sgs[2].color = gx::ColorF(0, 0, 0, 0.0f);

            gx::StopCollection* pShadowStops = nullptr;
            gx::RadialBrush* pShadowRad = nullptr;

            if (gx::Succeeded(pRT->CreateGradientStopCollection(sgs, 3, &pShadowStops)))
            {
                gx::RadialGradientBrushProperties props =
                    gx::RadialGradientBrushProperties_(
                        gx::Point2F(offsetX, offsetY),   // center in local brush coords
                        gx::Point2F(0, 0),
                        shadowRadius,
                        shadowRadius);

                if (gx::Succeeded(pRT->CreateRadialGradientBrush(props, pShadowStops, &pShadowRad)))
                {
                    // IMPORTANT: move the gradient to the ellipse position in world space:
                    pShadowRad->SetTransform(
                        gx::Matrix3x2F::Translation(b.x - offsetX, b.y - offsetY)
                    );

                    gx::EllipseData shadowEllipse =
                        gx::Ellipse(gx::Point2F(b.x + offsetX, b.y + offsetY),
                            shadowRadius, shadowRadius);

                    pRT->FillEllipse(&shadowEllipse, pShadowRad);
                }
            }

            gx::SafeRelease(&pShadowStops);
            gx::SafeRelease(&pShadowRad);
        }


        // --- END ADD ---

        // Save the original transform for restoration at the end of this ball.
        gfx::Matrix3x2 originalTransform;
        pRT->GetTransform(&originalTransform);

        // Build the radial gradient for THIS ball
        gx::StopCollection* pStops = nullptr;
        gx::RadialBrush* pRad = nullptr;

        // [+] NEW: Hint Move Glow Effect
        if (g_hintActive && b.id == g_hintTargetBallId && b.id != 0) {
            gx::SolidBrush* pGlow = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 0.4f, 0.7f, 0.8f), &pGlow); // Pink Glow
            if (pGlow) {
                gx::EllipseData glowE = gx::Ellipse(gx::Point2F(b.x, b.y), BALL_RADIUS * 1.8f, BALL_RADIUS * 1.8f);
                pRT->FillEllipse(&glowE, pGlow);
                gx::SafeRelease(&pGlow);
            }
        }

        // [+] NEW: Cyan Glow for Cue Ball during Ball-in-Hand
        if (b.id == 0 && !isDraggingCueBall && (currentGameState == BALL_IN_HAND_P1 || currentGameState == BALL_IN_HAND_P2)) {
            gx::SolidBrush* pCyanGlow = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 1.0f, 1.0f, 0.8f), &pCyanGlow); // Cyan Glow
            if (pCyanGlow) {
                gx::EllipseData glowE = gx::Ellipse(gx::Point2F(b.x, b.y), BALL_RADIUS * 1.8f, BALL_RADIUS * 1.8f);
                pRT->FillEllipse(&glowE, pCyanGlow);
                gx::SafeRelease(&pCyanGlow);
            }
        }

        // [+] NEW: Nine-Ball Target Pulse Effect (Gray expanding waves)
        // if (currentGameType == GameType::NINE_BALL && !g_isPracticeMode && !isOpeningBreakShot && b.id == lowestBallOnTable && b.id != 0) {
        if (g_nineBallTracking && currentGameType == GameType::NINE_BALL && !isOpeningBreakShot && b.id == lowestBallOnTable && b.id != 0) {
            gx::SolidBrush* pPulseBrush = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0.7f, 0.7f, 0.7f, 1.0f), &pPulseBrush); // Gray base
            if (pPulseBrush) {
                float elapsed = static_cast<unsigned long>(nowMs) / 1000.0f;
                const int numRings = 3;
                for (int i = 0; i < numRings; ++i) {
                    // Loop phase from 0.0 to 1.0
                    float phase = fmodf(elapsed * 1.5f + (i * (1.0f / numRings)), 1.0f);
                    // Radius expands from ball surface outward
                    float currentRadius = BALL_RADIUS + (BALL_RADIUS * 2.8f * phase);
                    // Alpha fades to 0 as it expands outward
                    float alpha = 0.8f * (1.0f - phase);

                    pPulseBrush->SetColor(gx::ColorF(0.75f, 0.75f, 0.75f, alpha));
                    gx::EllipseData pulseE = gx::Ellipse(gx::Point2F(b.x, b.y), currentRadius, currentRadius);
                    pRT->DrawEllipse(&pulseE, pPulseBrush, 2.0f); // Emitting wave
                }
                gx::SafeRelease(&pPulseBrush);
            }
        }

        gfx::GradientStop gs[3];
        gs[0].position = 0.0f;  gs[0].color = gx::ColorF(1, 1, 1, 0.95f);   // bright spot
        gs[1].position = 0.35f; gs[1].color = Lighten(b.color);               // transitional
        gs[2].position = 1.0f;  gs[2].color = b.color;                        // base colour

        pRT->CreateGradientStopCollection(gs, 3, &pStops);
        if (pStops)
        {
            // Place the hot-spot slightly towards top-left to look more 3-D,
            // then nudge it along the rotationAxis so the highlight follows travel.
            // This gives the illusion of 'spinning on the side'.
            float baseHotX = b.x - BALL_RADIUS * 0.4f;
            float baseHotY = b.y - BALL_RADIUS * 0.4f;

            // small dynamic offset based on rotationAxis and rotationAngle magnitude
            float axis = b.rotationAxis; // radians, perpendicular to travel
            float spinInfluence = 0.14f; // tweak: how much spin moves the highlight (0..0.4 typical)
            float offsetMag = (fmodf(fabsf(b.rotationAngle), 2.0f * PI) / (2.0f * PI)) * (BALL_RADIUS * spinInfluence);
            gfx::Vec2 origin = gx::Point2F(
                baseHotX + cosf(axis) * offsetMag,
                baseHotY + sinf(axis) * offsetMag
            );

            gx::RadialGradientBrushProperties props =
                gx::RadialGradientBrushProperties_(
                    origin,
                    gx::Point2F(0, 0),
                    BALL_RADIUS * 1.3f,
                    BALL_RADIUS * 1.3f);

            /*// Place the hotspot slightly towards top-left (in world coords)
            gfx::Vec2 origin = gx::Point2F(b.x - BALL_RADIUS * 0.4f,
                b.y - BALL_RADIUS * 0.4f);
            gx::RadialGradientBrushProperties props =
                gx::RadialGradientBrushProperties_(
                    origin,                        // gradientOrigin
                    gx::Point2F(0, 0),           // offset (unused)
                    BALL_RADIUS * 1.3f,            // radiusX
                    BALL_RADIUS * 1.3f);           // radiusY*/

            pRT->CreateRadialGradientBrush(props, pStops, &pRad);
            gx::SafeRelease(&pStops); // safe to release stops after brush creation
        }

        // Compute rotation transform (convert radians -> degrees)
        float angleDeg = (b.rotationAngle * 180.0f) / PI;
        gfx::Matrix3x2 rot = gx::Matrix3x2F::Rotation(angleDeg, gx::Point2F(b.x, b.y));
        // Apply rotation on top of existing transform
        pRT->SetTransform(rot * originalTransform);

        // Draw the ball (body)
        gx::EllipseData body = gx::Ellipse(gx::Point2F(b.x, b.y), BALL_RADIUS, BALL_RADIUS);
        if (pRad) pRT->FillEllipse(&body, pRad);

        // Stripes overlay (if applicable)
        if (b.type == BallType::STRIPE && pStripeBrush)
        {
            gfx::Rect stripe = gx::RectF(
                b.x - BALL_RADIUS,
                b.y - BALL_RADIUS * 0.40f,
                b.x + BALL_RADIUS,
                b.y + BALL_RADIUS * 0.40f);
            pRT->FillRectangle(&stripe, pStripeBrush);

            if (pRad)
            {
                gx::EllipseData inner = gx::Ellipse(gx::Point2F(b.x, b.y),
                    BALL_RADIUS * 0.60f, BALL_RADIUS * 0.60f);
                pRT->FillEllipse(&inner, pRad);
            }
        }

        // Draw number decal (skip cue ball)
        if (b.id != 0 && pBallNumFormat && pNumWhite && pNumBlack)
        {
            const float decalR = (b.type == BallType::STRIPE) ? BALL_RADIUS * 0.40f : BALL_RADIUS * 0.45f;
            gx::EllipseData decal = gx::Ellipse(gx::Point2F(b.x, b.y), decalR, decalR);
            pRT->FillEllipse(&decal, pNumWhite);
            pRT->DrawEllipse(&decal, pNumBlack, 0.8f);

            // Use std::wstring to avoid _snwprintf_s/wcslen and literal issues.
            std::wstring numText = std::to_wstring(b.id);
            gfx::Rect layout = gx::RectF(
                b.x - decalR, b.y - decalR,
                b.x + decalR, b.y + decalR);

            pRT->DrawTextW(
                numText.c_str(),
                static_cast<uint32_t>(numText.length()),
                pBallNumFormat,
                &layout,
                pNumBlack);
        }

        // Draw black border for the ball
        if (pBorderBrush)
            pRT->DrawEllipse(&body, pBorderBrush, 1.5f);

        // restore the render target transform for next objects
        pRT->SetTransform(originalTransform);

        // cleanup per-ball D2D resources
        gx::SafeRelease(&pRad);
    } // end for each ball

    gx::SafeRelease(&pStripeBrush);
    gx::SafeRelease(&pBorderBrush);
    gx::SafeRelease(&pNumWhite);
    gx::SafeRelease(&pNumBlack);
    gx::SafeRelease(&pMotionTrailBrush); // [+] NEW
}

} // namespace render
