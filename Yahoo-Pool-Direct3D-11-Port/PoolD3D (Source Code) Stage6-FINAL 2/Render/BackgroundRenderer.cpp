// =============================================================================
//  BackgroundRenderer.cpp - ported from your V76 drawing code (DrawCyberpunkBackground).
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

void BackgroundRenderer::DrawCyberpunkBackground(gx::Canvas* pRT) {
    if (!pRT) return;

    static const unsigned long long s_startTick = nowMs;
    const float timeSec = static_cast<float>(nowMs - s_startTick) * 0.001f;
    const gx::Size rtSize = pRT->GetSize();
    const float W = rtSize.width;
    const float H = rtSize.height;

    // Align vanishing point & centerpiece with the exact horizontal center of the pool table & HUD gap
    const float cx = TABLE_LEFT + TABLE_WIDTH * 0.5f;   // 500.0f
    const float yHorizon = TABLE_TOP - WOODEN_RAIL_THICKNESS - 1.0f; // 104.0f (right above outer rail)

    gx::SolidBrush* pSolid = nullptr;
    if (gx::Failed(pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 1.0f), &pSolid)) || !pSolid) {
        return;
    }

    // =========================================================================
    // 1. DEEP SYNTHWAVE SKY & ABYSSAL FLOOR BASE GRADIENTS
    // =========================================================================
    {
        gx::StopCollection* pSkyStops = nullptr;
        gfx::GradientStop skyStops[4] = {
            { 0.00f, gx::ColorF(0.02f, 0.01f, 0.07f, 1.0f) }, // Abyssal midnight indigo
            { 0.55f, gx::ColorF(0.11f, 0.02f, 0.25f, 1.0f) }, // Deep royal violet
            { 0.88f, gx::ColorF(0.28f, 0.04f, 0.42f, 1.0f) }, // Electric purple
            { 1.00f, gx::ColorF(0.55f, 0.06f, 0.45f, 1.0f) }  // Luminous magenta horizon bloom
        };
        if (gx::Succeeded(pRT->CreateGradientStopCollection(skyStops, 4, &pSkyStops)) && pSkyStops) {
            gx::LinearBrush* pSkyBrush = nullptr;
            if (gx::Succeeded(pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(0.0f, 0.0f), gx::Point2F(0.0f, yHorizon)),
                pSkyStops, &pSkyBrush)) && pSkyBrush) {
                pRT->FillRectangle(gx::RectF(0.0f, 0.0f, W, yHorizon), pSkyBrush);
                gx::SafeRelease(&pSkyBrush);
            }
            gx::SafeRelease(&pSkyStops);
        }

        gx::StopCollection* pFloorStops = nullptr;
        gfx::GradientStop floorStops[3] = {
            { 0.00f, gx::ColorF(0.16f, 0.02f, 0.28f, 1.0f) }, // Horizon purple mist
            { 0.22f, gx::ColorF(0.04f, 0.01f, 0.11f, 1.0f) }, // Underground club dark violet
            { 1.00f, gx::ColorF(0.01f, 0.01f, 0.04f, 1.0f) }  // Foreground obsidian void
        };
        if (gx::Succeeded(pRT->CreateGradientStopCollection(floorStops, 3, &pFloorStops)) && pFloorStops) {
            gx::LinearBrush* pFloorBrush = nullptr;
            if (gx::Succeeded(pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(0.0f, yHorizon), gx::Point2F(0.0f, H)),
                pFloorStops, &pFloorBrush)) && pFloorBrush) {
                pRT->FillRectangle(gx::RectF(0.0f, yHorizon, W, H), pFloorBrush);
                gx::SafeRelease(&pFloorBrush);
            }
            gx::SafeRelease(&pFloorStops);
        }
    }

    // =========================================================================
    // 2. VOLUMETRIC AMBIENT CLUB NEBULA ORBS (PERIMETER ATMOSPHERE)
    // =========================================================================
    {
        auto DrawGlowOrb = [&](float x, float y, float rx, float ry, gfx::Color col) {
            gx::StopCollection* pStops = nullptr;
            gfx::GradientStop stops[2] = {
                { 0.0f, col },
                { 1.0f, gx::ColorF(col.r, col.g, col.b, 0.0f) }
            };
            if (gx::Succeeded(pRT->CreateGradientStopCollection(stops, 2, &pStops)) && pStops) {
                gx::RadialBrush* pRad = nullptr;
                gx::RadialGradientBrushProperties props =
                    gx::RadialGradientBrushProperties_(gx::Point2F(x, y), gx::Point2F(0.0f, 0.0f), rx, ry);
                if (gx::Succeeded(pRT->CreateRadialGradientBrush(props, pStops, &pRad)) && pRad) {
                    pRT->FillRectangle(gx::RectF(x - rx, y - ry, x + rx, y + ry), pRad);
                    gx::SafeRelease(&pRad);
                }
                gx::SafeRelease(&pStops);
            }
        };

        DrawGlowOrb(W * 0.06f + sinf(timeSec * 0.45f) * 35.0f, H * 0.25f + cosf(timeSec * 0.35f) * 45.0f,
            240.0f, 220.0f, gx::ColorF(0.55f, 0.05f, 1.00f, 0.20f));
        DrawGlowOrb(W * 0.95f + cosf(timeSec * 0.40f) * 35.0f, H * 0.72f + sinf(timeSec * 0.50f) * 50.0f,
            260.0f, 240.0f, gx::ColorF(0.00f, 0.85f, 1.00f, 0.18f));
        DrawGlowOrb(W * 0.12f + cosf(timeSec * 0.30f) * 40.0f, H * 0.88f,
            280.0f, 180.0f, gx::ColorF(1.00f, 0.05f, 0.65f, 0.18f));
    }

    // =========================================================================
    // 3. TWINKLING STARFIELD & MATHEMATICAL ORBITAL ARCS (SKY)
    // =========================================================================
    {
        const int NUM_STARS = 75;
        for (int i = 0; i < NUM_STARS; ++i) {
            // Deterministic hash coordinates (no flicker from rand())
            float fx = fmodf(static_cast<float>((i * 397 + 53) % 1021) / 1021.0f, 1.0f) * W;
            float fy = fmodf(static_cast<float>((i * 613 + 17) % 997) / 997.0f, 1.0f) * (yHorizon - 6.0f);
            float twinkle = 0.35f + 0.65f * (0.5f + 0.5f * sinf(timeSec * (1.8f + (i % 5) * 0.45f) + i * 1.37f));
            float r = (i % 7 == 0) ? 1.8f : 1.05f;

            if (i % 3 == 0)
                pSolid->SetColor(gx::ColorF(0.45f, 0.95f, 1.00f, 0.85f * twinkle));
            else if (i % 3 == 1)
                pSolid->SetColor(gx::ColorF(0.85f, 0.55f, 1.00f, 0.80f * twinkle));
            else
                pSolid->SetColor(gx::ColorF(1.00f, 1.00f, 1.00f, 0.75f * twinkle));

            pRT->FillEllipse(gx::Ellipse(gx::Point2F(fx, fy), r, r), pSolid);
        }

        // Subtle mathematical orbital rings behind the sun
        pRT->PushAxisAlignedClip(gx::RectF(0.0f, 0.0f, W, yHorizon), gx::ANTIALIAS_MODE_ALIASED);
        for (int ring = 0; ring < 3; ++ring) {
            float rad = 64.0f + ring * 26.0f;
            pSolid->SetColor(gx::ColorF(0.75f, 0.35f, 1.00f, 0.16f - ring * 0.04f));
            pRT->DrawEllipse(gx::Ellipse(gx::Point2F(cx, yHorizon - 4.0f), rad * 1.45f, rad), pSolid, 1.0f);
        }
        pRT->PopAxisAlignedClip();
    }

    // =========================================================================
    // 4. SLICED RETROWAVE SUN + TRUE 3D ROTATING MATHEMATICAL DUAL-CRYSTAL
    // =========================================================================
    {
        const float sunRadius = 46.0f;
        const float sunCenterY = yHorizon - 8.0f;

        // Soft glowing sun corona
        gx::StopCollection* pCoronaStops = nullptr;
        gfx::GradientStop coronaStops[3] = {
            { 0.0f, gx::ColorF(1.00f, 0.25f, 0.75f, 0.55f) },
            { 0.5f, gx::ColorF(0.60f, 0.10f, 0.95f, 0.25f) },
            { 1.0f, gx::ColorF(0.35f, 0.02f, 0.65f, 0.00f) }
        };
        if (gx::Succeeded(pRT->CreateGradientStopCollection(coronaStops, 3, &pCoronaStops)) && pCoronaStops) {
            gx::RadialBrush* pCorona = nullptr;
            gx::RadialGradientBrushProperties props =
                gx::RadialGradientBrushProperties_(gx::Point2F(cx, sunCenterY), gx::Point2F(0.0f, 0.0f), 115.0f, 95.0f);
            if (gx::Succeeded(pRT->CreateRadialGradientBrush(props, pCoronaStops, &pCorona)) && pCorona) {
                pRT->PushAxisAlignedClip(gx::RectF(0.0f, 0.0f, W, yHorizon), gx::ANTIALIAS_MODE_ALIASED);
                pRT->FillRectangle(gx::RectF(cx - 120.0f, 0.0f, cx + 120.0f, yHorizon), pCorona);
                pRT->PopAxisAlignedClip();
                gx::SafeRelease(&pCorona);
            }
            gx::SafeRelease(&pCoronaStops);
        }

        // Sliced Retrowave Sun Disc (true transparent horizontal scanline cutouts)
        gx::StopCollection* pSunStops = nullptr;
        gfx::GradientStop sunStops[4] = {
            { 0.00f, gx::ColorF(1.00f, 0.92f, 0.35f, 0.95f) }, // Solar gold top
            { 0.38f, gx::ColorF(1.00f, 0.35f, 0.55f, 0.95f) }, // Neon coral-rose
            { 0.72f, gx::ColorF(0.92f, 0.10f, 0.72f, 0.92f) }, // Hot synth magenta
            { 1.00f, gx::ColorF(0.45f, 0.04f, 0.85f, 0.90f) }  // Deep electric violet
        };
        if (gx::Succeeded(pRT->CreateGradientStopCollection(sunStops, 4, &pSunStops)) && pSunStops) {
            gx::LinearBrush* pSunBrush = nullptr;
            if (gx::Succeeded(pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(
                    gx::Point2F(cx, sunCenterY - sunRadius),
                    gx::Point2F(cx, sunCenterY + sunRadius)),
                pSunStops, &pSunBrush)) && pSunBrush) {

                gx::EllipseData sunEllipse = gx::Ellipse(gx::Point2F(cx, sunCenterY), sunRadius, sunRadius);

                // Solid upper half of sun
                pRT->PushAxisAlignedClip(
                    gx::RectF(cx - sunRadius - 2.0f, 0.0f, cx + sunRadius + 2.0f, std::min(yHorizon, sunCenterY - 2.0f)),
                    gx::ANTIALIAS_MODE_ALIASED);
                pRT->FillEllipse(&sunEllipse, pSunBrush);
                pRT->PopAxisAlignedClip();

                // Animated horizontal bands in lower half of sun
                const float slicePhase = fmodf(timeSec * 0.45f, 1.0f);
                const int NUM_SLICES = 6;
                const float sliceZoneStart = sunCenterY - 2.0f;
                const float sliceZoneEnd = yHorizon;
                const float sliceStep = (sliceZoneEnd - sliceZoneStart) / static_cast<float>(NUM_SLICES);

                for (int s = 0; s < NUM_SLICES; ++s) {
                    float t0 = (static_cast<float>(s) + slicePhase) / static_cast<float>(NUM_SLICES);
                    float yTop = sliceZoneStart + t0 * (sliceZoneEnd - sliceZoneStart);
                    float fillFraction = std::clamp(0.82f - t0 * 0.55f, 0.25f, 0.82f);
                    float yBot = std::min(yHorizon, yTop + sliceStep * fillFraction);
                    if (yBot > yTop + 0.5f && yTop < yHorizon) {
                        pRT->PushAxisAlignedClip(
                            gx::RectF(cx - sunRadius - 2.0f, yTop, cx + sunRadius + 2.0f, yBot),
                            gx::ANTIALIAS_MODE_ALIASED);
                        pRT->FillEllipse(&sunEllipse, pSunBrush);
                        pRT->PopAxisAlignedClip();
                    }
                }
                gx::SafeRelease(&pSunBrush);
            }
            gx::SafeRelease(&pSunStops);
        }

        // True 3D Rotating Mathematical Dual-Octahedron Crystal centered on the sun
        auto DrawWireframeOctahedron = [&](float centerX, float centerY, float scale,
            float rotY, float rotX, gfx::Color edgeCol, gfx::Color glowCol) {
                const float verts[6][3] = {
                    {  1.0f,  0.0f,  0.0f }, { -1.0f,  0.0f,  0.0f },
                    {  0.0f,  1.0f,  0.0f }, {  0.0f, -1.0f,  0.0f },
                    {  0.0f,  0.0f,  1.0f }, {  0.0f,  0.0f, -1.0f }
                };
                const int edges[12][2] = {
                    {0,2}, {0,3}, {0,4}, {0,5},
                    {1,2}, {1,3}, {1,4}, {1,5},
                    {2,4}, {2,5}, {3,4}, {3,5}
                };

                gfx::Vec2 proj[6];
                float cy_r = cosf(rotY), sy_r = sinf(rotY);
                float cx_r = cosf(rotX), sx_r = sinf(rotX);

                for (int v = 0; v < 6; ++v) {
                    float x0 = verts[v][0], y0 = verts[v][1], z0 = verts[v][2];
                    // Rotate Y
                    float x1 = x0 * cy_r + z0 * sy_r;
                    float z1 = -x0 * sy_r + z0 * cy_r;
                    // Rotate X
                    float y2 = y0 * cx_r - z1 * sx_r;
                    float z2 = y0 * sx_r + z1 * cx_r;
                    float persp = 2.8f / (2.8f - z2 * 0.55f);
                    proj[v] = gx::Point2F(centerX + x1 * scale * persp, centerY + y2 * scale * persp);
                }

                // Outer neon halo pass
                pSolid->SetColor(glowCol);
                for (int e = 0; e < 12; ++e) {
                    pRT->DrawLine(proj[edges[e][0]], proj[edges[e][1]], pSolid, 3.6f);
                }
                // Crisp bright inner core
                pSolid->SetColor(edgeCol);
                for (int e = 0; e < 12; ++e) {
                    pRT->DrawLine(proj[edges[e][0]], proj[edges[e][1]], pSolid, 1.3f);
                }
                // Glowing mathematical vertex nodes
                pSolid->SetColor(gx::ColorF(1.0f, 1.0f, 1.0f, 0.90f));
                for (int v = 0; v < 6; ++v) {
                    pRT->FillEllipse(gx::Ellipse(proj[v], 1.8f, 1.8f), pSolid);
                }
        };

        DrawWireframeOctahedron(cx, sunCenterY - 12.0f, 26.0f, timeSec * 0.70f, 0.35f + sinf(timeSec * 0.5f) * 0.25f,
            gx::ColorF(0.65f, 0.98f, 1.0f, 0.95f), gx::ColorF(0.00f, 0.85f, 1.00f, 0.28f));
        DrawWireframeOctahedron(cx, sunCenterY - 12.0f, 13.0f, -timeSec * 1.15f, -0.45f + cosf(timeSec * 0.6f) * 0.25f,
            gx::ColorF(1.00f, 0.70f, 1.00f, 0.95f), gx::ColorF(1.00f, 0.05f, 0.80f, 0.32f));
    }

    // =========================================================================
    // 5. LOW-POLY TRIANGULATED PURPLE / VIOLET WIREFRAME MOUNTAINS
    // =========================================================================
    if (pFactory) {
        // Carefully sculpted peaks: dramatic on outer wings & flanking the sun, dipped in center
        struct RidgePt { float x; float y; float midX; float midY; };
        const RidgePt ridge[] = {
            {   0.0f, 72.0f,   0.0f, 92.0f },
            {  38.0f, 44.0f,  46.0f, 82.0f },
            {  78.0f, 66.0f,  84.0f, 88.0f },
            { 130.0f, 84.0f, 136.0f, 96.0f },
            { 205.0f, 74.0f, 212.0f, 92.0f },
            { 285.0f, 88.0f, 290.0f, 98.0f },
            { 355.0f, 72.0f, 362.0f, 90.0f },
            { 405.0f, 48.0f, 416.0f, 82.0f }, // Left peak framing the sun
            { 448.0f, 78.0f, 452.0f, 94.0f },
            { 500.0f, 96.0f, 500.0f, 102.0f }, // Center valley behind sun
            { 552.0f, 78.0f, 548.0f, 94.0f },
            { 595.0f, 48.0f, 584.0f, 82.0f }, // Right peak framing the sun
            { 645.0f, 72.0f, 638.0f, 90.0f },
            { 715.0f, 88.0f, 710.0f, 98.0f },
            { 795.0f, 74.0f, 788.0f, 92.0f },
            { 870.0f, 84.0f, 864.0f, 96.0f },
            { 940.0f, 62.0f, 932.0f, 86.0f },
            { 986.0f, 40.0f, 978.0f, 80.0f },
            {   W,    70.0f,   W,    92.0f }
        };
        const int NUM_RIDGE = static_cast<int>(sizeof(ridge) / sizeof(ridge[0]));

        auto DrawFacet = [&](gfx::Vec2 a, gfx::Vec2 b, gfx::Vec2 c,
            gfx::Color fillCol, gfx::Color wireCol) {
                gx::PathGeometry* pTri = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&pTri)) && pTri) {
                    gx::GeometrySink* pSink = nullptr;
                    if (gx::Succeeded(pTri->Open(&pSink)) && pSink) {
                        pSink->BeginFigure(a, gx::FIGURE_BEGIN_FILLED);
                        pSink->AddLine(b);
                        pSink->AddLine(c);
                        pSink->EndFigure(gx::FIGURE_END_CLOSED);
                        pSink->Close();
                        gx::SafeRelease(&pSink);
                    }
                    pSolid->SetColor(fillCol);
                    pRT->FillGeometry(pTri, pSolid);
                    pSolid->SetColor(wireCol);
                    pRT->DrawGeometry(pTri, pSolid, 1.0f);
                    gx::SafeRelease(&pTri);
                }
        };

        for (int i = 0; i < NUM_RIDGE - 1; ++i) {
            gfx::Vec2 p0 = gx::Point2F(ridge[i].x, ridge[i].y);
            gfx::Vec2 p1 = gx::Point2F(ridge[i + 1].x, ridge[i + 1].y);
            gfx::Vec2 m0 = gx::Point2F(ridge[i].midX, ridge[i].midY);
            gfx::Vec2 m1 = gx::Point2F(ridge[i + 1].midX, ridge[i + 1].midY);
            gfx::Vec2 h0 = gx::Point2F(ridge[i].x, yHorizon);
            gfx::Vec2 h1 = gx::Point2F(ridge[i + 1].x, yHorizon);

            // Upper mountain faces (alternating deep purple shades for crisp low-poly 3D relief)
            DrawFacet(p0, p1, m1, gx::ColorF(0.08f, 0.02f, 0.18f, 0.92f), gx::ColorF(0.70f, 0.18f, 1.00f, 0.45f));
            DrawFacet(p0, m1, m0, gx::ColorF(0.14f, 0.03f, 0.28f, 0.92f), gx::ColorF(0.55f, 0.22f, 0.98f, 0.40f));
            // Lower foothill faces down to horizon
            DrawFacet(m0, m1, h1, gx::ColorF(0.05f, 0.01f, 0.12f, 0.95f), gx::ColorF(0.45f, 0.12f, 0.85f, 0.32f));
            DrawFacet(m0, h1, h0, gx::ColorF(0.09f, 0.02f, 0.20f, 0.95f), gx::ColorF(0.88f, 0.22f, 0.95f, 0.28f));

            // Glowing ridge crest line + peak node
            pSolid->SetColor(gx::ColorF(0.95f, 0.35f, 1.00f, 0.78f));
            pRT->DrawLine(p0, p1, pSolid, 1.6f);
            if (ridge[i].y < 76.0f) {
                pSolid->SetColor(gx::ColorF(0.55f, 0.95f, 1.00f, 0.85f));
                pRT->FillEllipse(gx::Ellipse(p0, 2.0f, 2.0f), pSolid);
            }
        }
    }

    // =========================================================================
    // 6. ENDLESS 3D PERSPECTIVE SYNTHWAVE GRID & CYBER-HIGHWAY
    // =========================================================================
    {
        pRT->PushAxisAlignedClip(gx::RectF(0.0f, yHorizon, W, H), gx::ANTIALIAS_MODE_ALIASED);

        // Luminous horizon beam separating sky and floor
        pSolid->SetColor(gx::ColorF(0.95f, 0.25f, 1.00f, 0.35f));
        pRT->DrawLine(gx::Point2F(0.0f, yHorizon + 1.0f), gx::Point2F(W, yHorizon + 1.0f), pSolid, 5.0f);
        pSolid->SetColor(gx::ColorF(0.45f, 0.95f, 1.00f, 0.85f));
        pRT->DrawLine(gx::Point2F(0.0f, yHorizon + 0.5f), gx::Point2F(W, yHorizon + 0.5f), pSolid, 1.5f);

        // Perspective longitudinal radial rails converging to (cx, yHorizon)
        const int HALF_RAYS = 14;
        const float laneStep = 95.0f;
        for (int i = -HALF_RAYS; i <= HALF_RAYS; ++i) {
            float xBot = cx + static_cast<float>(i) * laneStep;
            bool isHighwayEdge = (i == -1 || i == 1);
            bool isCenterDivider = (i == 0);

            if (isHighwayEdge) {
                // Highlighted electric-cyan cyber-highway lane rails
                pSolid->SetColor(gx::ColorF(0.00f, 0.85f, 1.00f, 0.20f));
                pRT->DrawLine(gx::Point2F(cx, yHorizon), gx::Point2F(xBot, H), pSolid, 4.5f);
                pSolid->SetColor(gx::ColorF(0.25f, 0.96f, 1.00f, 0.72f));
                pRT->DrawLine(gx::Point2F(cx, yHorizon), gx::Point2F(xBot, H), pSolid, 1.4f);
            }
            else if (isCenterDivider) {
                pSolid->SetColor(gx::ColorF(1.00f, 0.20f, 0.85f, 0.45f));
                pRT->DrawLine(gx::Point2F(cx, yHorizon), gx::Point2F(xBot, H), pSolid, 1.2f);
            }
            else {
                // Classic purple/violet perspective grid rays
                float fade = 1.0f - (fabsf(static_cast<float>(i)) / static_cast<float>(HALF_RAYS + 2)) * 0.45f;
                pSolid->SetColor(gx::ColorF(0.68f, 0.14f, 1.00f, 0.16f * fade));
                pRT->DrawLine(gx::Point2F(cx, yHorizon), gx::Point2F(xBot, H), pSolid, 3.2f);
                pSolid->SetColor(gx::ColorF(0.84f, 0.28f, 1.00f, 0.50f * fade));
                pRT->DrawLine(gx::Point2F(cx, yHorizon), gx::Point2F(xBot, H), pSolid, 1.1f);
            }
        }

        // Scrolling perspective horizontal depth lines (cubic Z-foreshortening)
        const int NUM_Z_LINES = 18;
        const float zScroll = fmodf(timeSec * 0.45f, 1.0f);
        for (int k = 0; k < NUM_Z_LINES; ++k) {
            float t = (static_cast<float>(k) + zScroll) / static_cast<float>(NUM_Z_LINES);
            float yLine = yHorizon + (H - yHorizon) * (t * t * t);
            float alpha = 0.10f + 0.55f * t;

            // Color transitions smoothly from violet-magenta at horizon to electric cyan-purple in foreground
            float rCol = 0.85f - 0.55f * t;
            float gCol = 0.12f + 0.65f * t;
            float bCol = 1.00f;

            pSolid->SetColor(gx::ColorF(rCol, gCol, bCol, alpha * 0.28f));
            pRT->DrawLine(gx::Point2F(0.0f, yLine), gx::Point2F(W, yLine), pSolid, 3.8f);

            pSolid->SetColor(gx::ColorF(rCol, gCol, bCol, alpha));
            pRT->DrawLine(gx::Point2F(0.0f, yLine), gx::Point2F(W, yLine), pSolid, 1.1f + t * 0.8f);
        }

        pRT->PopAxisAlignedClip();
    }

    // =========================================================================
    // 7. GLITZY UNDERGROUND CLUB SWEEPING SPOTLIGHTS & LASER CONES
    // =========================================================================
    if (pFactory) {
        auto DrawSpotlightBeam = [&](gfx::Vec2 origin, float baseAngle, float sweepAmp,
            float sweepFreq, float phase, float halfSpread, float length, gfx::Color col) {
                float a = baseAngle + sinf(timeSec * sweepFreq + phase) * sweepAmp;
                gfx::Vec2 pA = gx::Point2F(origin.x + cosf(a - halfSpread) * length, origin.y + sinf(a - halfSpread) * length);
                gfx::Vec2 pB = gx::Point2F(origin.x + cosf(a + halfSpread) * length, origin.y + sinf(a + halfSpread) * length);

                gx::PathGeometry* pBeam = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&pBeam)) && pBeam) {
                    gx::GeometrySink* pSink = nullptr;
                    if (gx::Succeeded(pBeam->Open(&pSink)) && pSink) {
                        pSink->BeginFigure(origin, gx::FIGURE_BEGIN_FILLED);
                        pSink->AddLine(pA);
                        pSink->AddLine(pB);
                        pSink->EndFigure(gx::FIGURE_END_CLOSED);
                        pSink->Close();
                        gx::SafeRelease(&pSink);
                    }

                    gx::StopCollection* pStops = nullptr;
                    gfx::GradientStop stops[2] = {
                        { 0.0f, col },
                        { 1.0f, gx::ColorF(col.r, col.g, col.b, 0.0f) }
                    };
                    if (gx::Succeeded(pRT->CreateGradientStopCollection(stops, 2, &pStops)) && pStops) {
                        gx::LinearBrush* pBeamBrush = nullptr;
                        gfx::Vec2 tipMid = gx::Point2F((pA.x + pB.x) * 0.5f, (pA.y + pB.y) * 0.5f);
                        if (gx::Succeeded(pRT->CreateLinearGradientBrush(
                            gx::LinearGradientBrushProperties_(origin, tipMid), pStops, &pBeamBrush)) && pBeamBrush) {
                            pRT->FillGeometry(pBeam, pBeamBrush);
                            gx::SafeRelease(&pBeamBrush);
                        }
                        gx::SafeRelease(&pStops);
                    }
                    gx::SafeRelease(&pBeam);
                }
        };

        // Two upper-corner sweeping spotlights + two lower-corner upward lasers
        DrawSpotlightBeam(gx::Point2F(20.0f, -10.0f), 0.92f, 0.38f, 0.72f, 0.0f, 0.075f, 780.0f, gx::ColorF(0.00f, 0.90f, 1.00f, 0.14f));
        DrawSpotlightBeam(gx::Point2F(W - 20.0f, -10.0f), PI - 0.92f, 0.38f, 0.65f, 1.6f, 0.075f, 780.0f, gx::ColorF(1.00f, 0.08f, 0.80f, 0.14f));
        DrawSpotlightBeam(gx::Point2F(0.0f, H + 10.0f), -0.95f, 0.30f, 0.85f, 0.8f, 0.045f, 520.0f, gx::ColorF(0.70f, 0.20f, 1.00f, 0.13f));
        DrawSpotlightBeam(gx::Point2F(W, H + 10.0f), -PI + 0.95f, 0.30f, 0.78f, 2.4f, 0.045f, 520.0f, gx::ColorF(0.00f, 0.90f, 1.00f, 0.13f));
    }

    // =========================================================================
    // 8. FLOATING NEON BOKEH ORBS & CYBERPUNK DIAMOND SHARDS (OUTER CORRIDORS)
    // =========================================================================
    if (pFactory) {
        const int NUM_MOTES = 24;
        for (int i = 0; i < NUM_MOTES; ++i) {
            // Place motes primarily in the left/right corridors and bottom margin
            bool leftSide = (i % 2 == 0);
            float baseX = leftSide
                ? (12.0f + static_cast<float>((i * 29) % 44))
                : (TABLE_RIGHT + WOODEN_RAIL_THICKNESS + 12.0f + static_cast<float>((i * 31) % 62));
            float speed = 18.0f + static_cast<float>((i % 5) * 7);
            float py = H - fmodf(timeSec * speed + i * 53.0f, H + 40.0f) + 20.0f;
            float px = baseX + sinf(timeSec * 1.4f + i * 0.9f) * 6.0f;
            float sz = 2.5f + static_cast<float>(i % 4) * 1.1f;

            gfx::Color moteCol = (i % 3 == 0)
                ? gx::ColorF(0.00f, 0.95f, 1.00f, 0.45f)
                : ((i % 3 == 1) ? gx::ColorF(1.00f, 0.10f, 0.78f, 0.45f)
                    : gx::ColorF(0.70f, 0.35f, 1.00f, 0.45f));

            if (i % 2 == 0) {
                // Crisp wireframe rotating diamond shard
                gx::PathGeometry* pDia = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&pDia)) && pDia) {
                    gx::GeometrySink* pSink = nullptr;
                    if (gx::Succeeded(pDia->Open(&pSink)) && pSink) {
                        pSink->BeginFigure(gx::Point2F(px, py - sz), gx::FIGURE_BEGIN_FILLED);
                        pSink->AddLine(gx::Point2F(px + sz * 0.75f, py));
                        pSink->AddLine(gx::Point2F(px, py + sz));
                        pSink->AddLine(gx::Point2F(px - sz * 0.75f, py));
                        pSink->EndFigure(gx::FIGURE_END_CLOSED);
                        pSink->Close();
                        gx::SafeRelease(&pSink);
                    }
                    pSolid->SetColor(gx::ColorF(moteCol.r, moteCol.g, moteCol.b, 0.18f));
                    pRT->FillGeometry(pDia, pSolid);
                    pSolid->SetColor(gx::ColorF(moteCol.r, moteCol.g, moteCol.b, 0.65f));
                    pRT->DrawGeometry(pDia, pSolid, 1.0f);
                    gx::SafeRelease(&pDia);
                }
            }
            else {
                // Soft club bokeh light dot
                pSolid->SetColor(gx::ColorF(moteCol.r, moteCol.g, moteCol.b, 0.16f));
                pRT->FillEllipse(gx::Ellipse(gx::Point2F(px, py), sz * 2.0f, sz * 2.0f), pSolid);
                pSolid->SetColor(gx::ColorF(1.0f, 1.0f, 1.0f, 0.55f));
                pRT->FillEllipse(gx::Ellipse(gx::Point2F(px, py), sz * 0.45f, sz * 0.45f), pSolid);
            }
        }
    }

    // =========================================================================
    // 9. BOTTOM-BORDER CLUB SYNTHWAVE SPECTRUM EQUALIZER (Y = 665..696)
    // =========================================================================
    {
        const int NUM_HALF_BARS = 24; // 48 bars symmetric around table center cx
        const float barW = 10.0f;
        const float barGap = 5.0f;
        const float baseLineY = H - 5.0f;
        const float maxBarH = 26.0f;

        for (int i = 0; i < NUM_HALF_BARS; ++i) {
            float norm = static_cast<float>(i) / static_cast<float>(NUM_HALF_BARS - 1);
            // Multi-harmonic beat envelope (center bass hits hardest, outer treble ripples)
            float wave1 = 0.5f + 0.5f * sinf(timeSec * 6.2f - norm * 5.0f);
            float wave2 = 0.5f + 0.5f * cosf(timeSec * 9.5f + i * 0.85f);
            float wave3 = 0.5f + 0.5f * sinf(timeSec * 3.1f + norm * 3.0f);
            float level = (1.0f - norm * 0.40f) * (0.25f + 0.40f * wave1 + 0.25f * wave2 + 0.10f * wave3);
            float barH = 3.0f + std::clamp(level, 0.0f, 1.0f) * maxBarH;

            // Color sweep: bright electric cyan at center -> violet -> hot magenta on outer wings
            float rC = 0.05f + 0.95f * norm;
            float gC = 0.92f * (1.0f - norm * 0.85f);
            float bC = 1.00f - 0.20f * norm;

            float offset = (barGap * 0.5f) + i * (barW + barGap);
            float xRight = cx + offset;
            float xLeft = cx - offset - barW;

            // Draw subtle glow & crisp core bar on both mirrored sides
            pSolid->SetColor(gx::ColorF(rC, gC, bC, 0.22f));
            pRT->FillRectangle(gx::RectF(xRight - 1.5f, baseLineY - barH - 1.5f, xRight + barW + 1.5f, baseLineY), pSolid);
            pRT->FillRectangle(gx::RectF(xLeft - 1.5f, baseLineY - barH - 1.5f, xLeft + barW + 1.5f, baseLineY), pSolid);

            pSolid->SetColor(gx::ColorF(rC, gC, bC, 0.62f));
            pRT->FillRectangle(gx::RectF(xRight, baseLineY - barH, xRight + barW, baseLineY), pSolid);
            pRT->FillRectangle(gx::RectF(xLeft, baseLineY - barH, xLeft + barW, baseLineY), pSolid);

            // Bright white-neon peak cap
            pSolid->SetColor(gx::ColorF(1.0f, 1.0f, 1.0f, 0.78f));
            pRT->FillRectangle(gx::RectF(xRight, baseLineY - barH, xRight + barW, baseLineY - barH + 2.0f), pSolid);
            pRT->FillRectangle(gx::RectF(xLeft, baseLineY - barH, xLeft + barW, baseLineY - barH + 2.0f), pSolid);
        }
    }

    // =========================================================================
    // 10. POOL TABLE NEON UNDER-GLOW HALO & CYBERPUNK CORNER FRAMING
    // =========================================================================
    {
        const float tL = TABLE_LEFT - WOODEN_RAIL_THICKNESS;
        const float tT = TABLE_TOP - WOODEN_RAIL_THICKNESS;
        const float tR = TABLE_RIGHT + WOODEN_RAIL_THICKNESS;
        const float tB = TABLE_BOTTOM + WOODEN_RAIL_THICKNESS;

        // Smooth color breathing between electric cyan and neon magenta-violet
        float pulse = 0.5f + 0.5f * sinf(timeSec * 1.8f);
        float haloR = 0.05f + 0.85f * pulse;
        float haloG = 0.85f * (1.0f - pulse * 0.82f);
        float haloB = 1.00f;

        for (int layer = 4; layer >= 1; --layer) {
            float exp = static_cast<float>(layer) * 6.5f;
            float alpha = 0.24f / static_cast<float>(layer);
            pSolid->SetColor(gx::ColorF(haloR, haloG, haloB, alpha));
            gx::RoundedRectData haloRect = gx::RoundedRect(
                gx::RectF(tL - exp, tT - exp, tR + exp, tB + exp), 18.0f + exp * 0.4f, 18.0f + exp * 0.4f);
            pRT->DrawRoundedRectangle(&haloRect, pSolid, 3.0f);
        }

        // Sharp neon perimeter trim hugging the table frame
        pSolid->SetColor(gx::ColorF(haloR, haloG, haloB, 0.65f));
        gx::RoundedRectData trimRect = gx::RoundedRect(gx::RectF(tL - 2.0f, tT - 2.0f, tR + 2.0f, tB + 2.0f), 12.0f, 12.0f);
        pRT->DrawRoundedRectangle(&trimRect, pSolid, 1.5f);

        // Angled Cyberpunk Corner L-Brackets cleared nicely outside corner pocket backdrops
        const float cOff = 22.0f;
        const float armLen = 18.0f;
        pSolid->SetColor(gx::ColorF(0.20f, 0.96f, 1.00f, 0.72f));
        // Top-Left
        pRT->DrawLine(gx::Point2F(tL - cOff, tT - cOff + armLen), gx::Point2F(tL - cOff, tT - cOff), pSolid, 2.0f);
        pRT->DrawLine(gx::Point2F(tL - cOff, tT - cOff), gx::Point2F(tL - cOff + armLen, tT - cOff), pSolid, 2.0f);
        // Top-Right
        pRT->DrawLine(gx::Point2F(tR + cOff - armLen, tT - cOff), gx::Point2F(tR + cOff, tT - cOff), pSolid, 2.0f);
        pRT->DrawLine(gx::Point2F(tR + cOff, tT - cOff), gx::Point2F(tR + cOff, tT - cOff + armLen), pSolid, 2.0f);
        // Bottom-Left
        pRT->DrawLine(gx::Point2F(tL - cOff, tB + cOff - armLen), gx::Point2F(tL - cOff, tB + cOff), pSolid, 2.0f);
        pRT->DrawLine(gx::Point2F(tL - cOff, tB + cOff), gx::Point2F(tL - cOff + armLen, tB + cOff), pSolid, 2.0f);
        // Bottom-Right
        pRT->DrawLine(gx::Point2F(tR + cOff - armLen, tB + cOff), gx::Point2F(tR + cOff, tB + cOff), pSolid, 2.0f);
        pRT->DrawLine(gx::Point2F(tR + cOff, tB + cOff), gx::Point2F(tR + cOff, tB + cOff - armLen), pSolid, 2.0f);
    }

    // =========================================================================
    // 11. SUBTLE RETROWAVE CRT SCANLINES ACROSS BACKGROUND
    // =========================================================================
    pSolid->SetColor(gx::ColorF(0.0f, 0.0f, 0.0f, 0.08f));
    for (float y = 0.0f; y < H; y += 4.0f) {
        pRT->DrawLine(gx::Point2F(0.0f, y), gx::Point2F(W, y), pSolid, 1.0f);
    }

    gx::SafeRelease(&pSolid);
}

} // namespace render
