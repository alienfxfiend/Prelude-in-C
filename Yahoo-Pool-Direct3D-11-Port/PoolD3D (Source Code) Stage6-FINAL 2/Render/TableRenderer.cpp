// =============================================================================
//  TableRenderer.cpp - ported from your V76 drawing code (DrawWoodGrainStreaks, DrawTable).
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

void TableRenderer::DrawWoodGrainStreaks(gx::Canvas* pRT, gx::Factory* pFactory,
    const gfx::Rect& rect, bool horizontal)
{
    if (!pRT || !pFactory) return;

    float width = rect.right - rect.left;
    float height = rect.bottom - rect.top;

    // Dark patch brush (soft, low opacity for natural wood look)
    gx::SolidBrush* pPatchBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(0.06f, 0.03f, 0.01f, 0.28f), &pPatchBrush);
    if (!pPatchBrush) return;

    // Slightly darker patches for depth
    gx::SolidBrush* pDarkPatchBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(0.04f, 0.02f, 0.005f, 0.22f), &pDarkPatchBrush);

    if (horizontal)
    {
        // === HORIZONTAL RAILS (top/bottom) ===
        // Create soft, irregular dark patches instead of lines
        const int NUM_PATCHES = 11;
        for (int i = 0; i < NUM_PATCHES; ++i)
        {
            float t = (i + 0.5f) / NUM_PATCHES;
            float centerX = rect.left + width * t;
            float centerY = rect.top + height * (0.35f + ((i % 3) - 1) * 0.15f);

            // Vary size and shape for natural look
            float w = 18.0f + (i % 4) * 6.0f;
            float h = 4.5f + (i % 3) * 2.0f;

            // Slight random offset for organic feel
            float offsetX = ((i * 17) % 7 - 3) * 4.0f;
            float offsetY = ((i * 11) % 5 - 2) * 1.5f;

            gx::EllipseData patch = gx::Ellipse(
                gx::Point2F(centerX + offsetX, centerY + offsetY), w, h
            );

            pRT->FillEllipse(&patch, pPatchBrush);

            // Add a few darker overlapping patches for depth
            if (i % 3 == 0) {
                gx::EllipseData darkPatch = gx::Ellipse(
                    gx::Point2F(centerX + offsetX * 0.6f, centerY + offsetY * 0.7f),
                    w * 0.55f, h * 0.7f
                );
                pRT->FillEllipse(&darkPatch, pDarkPatchBrush);
            }
        }
    }
    else
    {
        // === VERTICAL RAILS (left/right) ===
        const int NUM_PATCHES = 9;
        for (int i = 0; i < NUM_PATCHES; ++i)
        {
            float t = (i + 0.5f) / NUM_PATCHES;
            float centerX = rect.left + width * (0.4f + ((i % 3) - 1) * 0.12f);
            float centerY = rect.top + height * t;

            float w = 4.0f + (i % 3) * 2.0f;
            float h = 16.0f + (i % 4) * 5.0f;

            float offsetX = ((i * 13) % 5 - 2) * 1.2f;
            float offsetY = ((i * 19) % 7 - 3) * 4.0f;

            gx::EllipseData patch = gx::Ellipse(
                gx::Point2F(centerX + offsetX, centerY + offsetY), w, h
            );

            pRT->FillEllipse(&patch, pPatchBrush);

            if (i % 3 == 0) {
                gx::EllipseData darkPatch = gx::Ellipse(
                    gx::Point2F(centerX + offsetX * 0.6f, centerY + offsetY * 0.7f),
                    w * 0.65f, h * 0.55f
                );
                pRT->FillEllipse(&darkPatch, pDarkPatchBrush);
            }
        }
    }

    gx::SafeRelease(&pPatchBrush);
    gx::SafeRelease(&pDarkPatchBrush);
}

void TableRenderer::DrawTable(gx::Canvas* pRT, gx::Factory* pFactory) {
    if (!pRT || !pFactory) return;

    // --- Layer 0: Black Pocket Backdrops (Optional, but makes pockets look deeper) ---
    gx::SolidBrush* pPocketBackdropBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pPocketBackdropBrush);
    if (pPocketBackdropBrush) {
        for (int i = 0; i < 6; ++i) {
            float currentVisualRadius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
            gx::EllipseData backdrop = gx::Ellipse(pocketPositions[i], currentVisualRadius + 5.0f, currentVisualRadius + 5.0f);
            pRT->FillEllipse(&backdrop, pPocketBackdropBrush);
        }
        gx::SafeRelease(&pPocketBackdropBrush);
    }

    // --- Layer 1: Base Felt Surface ---
    gx::SolidBrush* pFeltBrush = nullptr;
    pRT->CreateSolidColorBrush(TABLE_COLOR, &pFeltBrush);
    if (!pFeltBrush) return;
    gfx::Rect tableRect = gx::RectF(TABLE_LEFT, TABLE_TOP, TABLE_RIGHT, TABLE_BOTTOM);
    pRT->FillRectangle(&tableRect, pFeltBrush);
    gx::SafeRelease(&pFeltBrush); // Release now, it's not needed for the rest of the function

    // --- Layer 2: Center Spotlight Effect ---
    // This is your original, preserved spotlight code.
    /* {
        gx::RadialBrush* pSpot = nullptr;
        gx::StopCollection* pStops = nullptr;
        gfx::Color centreClr = gx::ColorF(
            std::min(1.f, TABLE_COLOR.r * 1.60f),
            std::min(1.f, TABLE_COLOR.g * 1.60f),
            std::min(1.f, TABLE_COLOR.b * 1.60f));
        const gfx::GradientStop gs[3] =
        {
            { 0.0f, gx::ColorF(centreClr.r, centreClr.g, centreClr.b, 0.95f) },
            { 0.8f, gx::ColorF(TABLE_COLOR.r, TABLE_COLOR.g, TABLE_COLOR.b, 0.55f) }, // Pushed gradient mid-point out
            { 1.0f, gx::ColorF(TABLE_COLOR.r, TABLE_COLOR.g, TABLE_COLOR.b, 0.0f) }
        };
        pRT->CreateGradientStopCollection(gs, 3, &pStops);
        if (pStops)
        {
            gfx::Rect rc = tableRect;
            const float PAD = 18.0f;
            rc.left += PAD;  rc.top += PAD;
            rc.right -= PAD;  rc.bottom -= PAD;
            gfx::Vec2 centre = gx::Point2F(
                (rc.left + rc.right) / 2.0f,
                (rc.top + rc.bottom) / 2.0f);
            float rx = (rc.right - rc.left) * 0.9f; // Increased spotlight radius
            float ry = (rc.bottom - rc.top) * 0.9f; // Increased spotlight radius
            gx::RadialGradientBrushProperties props =
                gx::RadialGradientBrushProperties_(
                    centre,
                    gx::Point2F(0, 0),
                    rx, ry);
            pRT->CreateRadialGradientBrush(props, pStops, &pSpot);
            pStops->Release();
        }
        if (pSpot)
        {
            const float RADIUS = 20.0f;
            gx::RoundedRectData spotlightRR =
                gx::RoundedRect(tableRect, RADIUS, RADIUS);
            pRT->FillRoundedRectangle(&spotlightRR, pSpot);
            pSpot->Release();
        }
    }*/
    // --- Layer 2: Center Spotlight Effect (INTENSIFIED) ---
    {
        gx::RadialBrush* pSpot = nullptr;
        gx::StopCollection* pStops = nullptr;

        // stronger center color multiplier => brighter highlight
        const float CENTER_MULT = 2.20f; // was 1.60f
        gfx::Color centreClr = gx::ColorF(
            std::min(1.f, TABLE_COLOR.r * CENTER_MULT),
            std::min(1.f, TABLE_COLOR.g * CENTER_MULT),
            std::min(1.f, TABLE_COLOR.b * CENTER_MULT));

        // more intense center alpha, larger bright mid area
        const gfx::GradientStop gs[3] =
        {
            { 0.0f, gx::ColorF(centreClr.r, centreClr.g, centreClr.b, 1.00f) }, // stronger center alpha
            { 0.60f, gx::ColorF(TABLE_COLOR.r, TABLE_COLOR.g, TABLE_COLOR.b, 0.80f) }, // mid point moved in & brighter
            { 1.0f, gx::ColorF(TABLE_COLOR.r, TABLE_COLOR.g, TABLE_COLOR.b, 0.0f) }
        };

        pRT->CreateGradientStopCollection(gs, 3, &pStops);
        if (pStops)
        {
            gfx::Rect rc = tableRect;
            const float PAD = 8.0f; // smaller inset -> spotlight visually larger
            rc.left += PAD;  rc.top += PAD;
            rc.right -= PAD;  rc.bottom -= PAD;

            gfx::Vec2 centre = gx::Point2F(
                (rc.left + rc.right) * 0.5f,
                (rc.top + rc.bottom) * 0.5f);

            // increase radius slightly to expand overall spot
            float rx = (rc.right - rc.left) * 1.05f; // was 0.9f
            float ry = (rc.bottom - rc.top) * 1.05f; // was 0.9f

            gx::RadialGradientBrushProperties props =
                gx::RadialGradientBrushProperties_(centre, gx::Point2F(0, 0), rx, ry);

            pRT->CreateRadialGradientBrush(props, pStops, &pSpot);
            pStops->Release();
        }

        if (pSpot)
        {
            const float RADIUS = 12.0f; // corner rounding only; lower is fine
            gx::RoundedRectData spotlightRR = gx::RoundedRect(tableRect, RADIUS, RADIUS);
            pRT->FillRoundedRectangle(&spotlightRR, pSpot);
            pSpot->Release();
        }
    }

    // --- Layer 3: Grainy Felt Texture ---
    // This is your original, preserved grain code.
    gx::SolidBrush* pGrainBrush = nullptr;
    pRT->CreateSolidColorBrush(TABLE_COLOR, &pGrainBrush);
    if (pGrainBrush)
    {
        const int NUM_GRAINS = 20000;
        for (int i = 0; i < NUM_GRAINS; ++i)
        {
            float x = TABLE_LEFT + (rand() % (int)TABLE_WIDTH);
            float y = TABLE_TOP + (rand() % (int)TABLE_HEIGHT);
            float colorFactor = 0.85f + (rand() % 31) / 100.0f;
            gfx::Color grainColor = gx::ColorF(
                std::clamp(TABLE_COLOR.r * colorFactor, 0.0f, 1.0f),
                std::clamp(TABLE_COLOR.g * colorFactor, 0.0f, 1.0f),
                std::clamp(TABLE_COLOR.b * colorFactor, 0.0f, 1.0f),
                0.75f
            );
            pGrainBrush->SetColor(grainColor);
            pRT->FillRectangle(gx::RectF(x, y, x + 1.0f, y + 1.0f), pGrainBrush);
        }
        gx::SafeRelease(&pGrainBrush);
    }

    // --- Layer 4: Black Pocket Holes ---
    // These are drawn on top of the felt but will be underneath the cushions.
    gx::SolidBrush* pPocketBrush = nullptr;
    gx::SolidBrush* pRimBorderBrush = nullptr; // <<< ADD: Brush for the inner gray border
    const float rimBorderAlpha = 0.5f; // <<< DEFINE: Alpha constant here (0.0 to 1.0)
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Black), &pPocketBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::LightGray, rimBorderAlpha), &pRimBorderBrush); // <<< ADD: Light gray, semi-transparent
    //if (pPocketBrush) {
    if (pPocketBrush && pRimBorderBrush) { // <<< MODIFY: Check both brushes
        for (int i = 0; i < 6; ++i) {
            float radius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
            pRT->FillEllipse(gx::Ellipse(pocketPositions[i], radius, radius), pPocketBrush);

            // --- ADD: Draw the light-gray inner border ---
            float borderPadding = 3.5f; // How far inside the black edge the border starts
            float borderThickness = 4.5f; // How thick the gray line is
            float borderInnerRadius = radius - borderPadding - (borderThickness / 2.0f); // Radius for the center of the border line

            if (borderInnerRadius > 0) { // Only draw if the radius is positive
                pRT->DrawEllipse(gx::Ellipse(pocketPositions[i], borderInnerRadius, borderInnerRadius), pRimBorderBrush, borderThickness);
            }
            // --- END ADD ---
        }
        gx::SafeRelease(&pRimBorderBrush); // <<< ADD: Release the new brush
        //gx::SafeRelease(&pPocketBrush);
    }
    // --- ADD: Handle case where only one brush was created ---
    else {
        gx::SafeRelease(&pPocketBrush);
        gx::SafeRelease(&pRimBorderBrush);
    }

    // --- FOOLPROOF FIX: Draw Unified Rails and V-Cut Inner Rim ---
// This new block draws both the outer wooden rails and the inner gradient rim
// with the correct 45-degree V-Cut chamfers at the pockets.

    // Part 1: Draw the Outer Wooden Rails (Gradient 3D Look)
    // We'll create a small multi-stop gradient that reads like polished wood.
    {
        // Gradient stops for wood: bright strip (edge highlight) -> mid wood -> dark outer edge
        gx::StopCollection* pRailStops = nullptr;
        gfx::GradientStop railStops[3] = {
            { 0.0f, gx::ColorF(0.78f, 0.50f, 0.28f, 1.0f) }, // warm highlight
            { 0.5f, gx::ColorF(0.45f, 0.25f, 0.13f, 1.0f) }, // mid wood
            { 1.0f, gx::ColorF(0.18f, 0.09f, 0.04f, 1.0f) }  // dark edge
        };
        if (gx::Succeeded(pRT->CreateGradientStopCollection(railStops, 3, &pRailStops)) && pRailStops) {
            // Create a vertical gradient brush for top & bottom rails (light at inner edge -> dark at outer edge)
            gx::LinearBrush* pRailTopBrush = nullptr;
            gx::LinearBrush* pRailBottomBrush = nullptr;
            pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(0, TABLE_TOP - WOODEN_RAIL_THICKNESS), gx::Point2F(0, TABLE_TOP)),
                pRailStops, &pRailTopBrush);
            pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(0, TABLE_BOTTOM), gx::Point2F(0, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS)),
                pRailStops, &pRailBottomBrush);

            // Create a horizontal gradient brush for left & right rails (light at inner edge -> dark at outer edge)
            gx::LinearBrush* pRailLeftBrush = nullptr;
            gx::LinearBrush* pRailRightBrush = nullptr;
            pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(TABLE_LEFT - WOODEN_RAIL_THICKNESS, 0), gx::Point2F(TABLE_LEFT, 0)),
                pRailStops, &pRailLeftBrush);
            pRT->CreateLinearGradientBrush(
                gx::LinearGradientBrushProperties_(gx::Point2F(TABLE_RIGHT, 0), gx::Point2F(TABLE_RIGHT + WOODEN_RAIL_THICKNESS, 0)),
                pRailStops, &pRailRightBrush);

            // Draw top rails (split by middle pocket) using gradient brushes
            if (pRailTopBrush) {
                gfx::Rect topRailA = gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP - WOODEN_RAIL_THICKNESS, TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP);
                gfx::Rect topRailB = gx::RectF(TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP - WOODEN_RAIL_THICKNESS, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP);
                pRT->FillRectangle(topRailA, pRailTopBrush);
                pRT->FillRectangle(topRailB, pRailTopBrush);
                // [+] NEW: Wood grain texture
                DrawWoodGrainStreaks(pRT, pFactory, topRailA, true);
                DrawWoodGrainStreaks(pRT, pFactory, topRailB, true);
            }

            // Draw bottom rails
            if (pRailBottomBrush) {
                gfx::Rect bottomRailA = gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM, TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS);
                gfx::Rect bottomRailB = gx::RectF(TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS);
                pRT->FillRectangle(bottomRailA, pRailBottomBrush);
                pRT->FillRectangle(bottomRailB, pRailBottomBrush);
                // [+] NEW: Wood grain texture
                DrawWoodGrainStreaks(pRT, pFactory, bottomRailA, true);
                DrawWoodGrainStreaks(pRT, pFactory, bottomRailB, true);
            }

            // Draw side rails
            if (pRailLeftBrush) {
                gfx::Rect leftRail = gx::RectF(TABLE_LEFT - WOODEN_RAIL_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS, TABLE_LEFT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS);
                pRT->FillRectangle(leftRail, pRailLeftBrush);
                // [+] NEW: Wood grain texture
                DrawWoodGrainStreaks(pRT, pFactory, leftRail, false);
            }
            if (pRailRightBrush) {
                gfx::Rect rightRail = gx::RectF(TABLE_RIGHT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS, TABLE_RIGHT + WOODEN_RAIL_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS);
                pRT->FillRectangle(rightRail, pRailRightBrush);
                // [+] NEW: Wood grain texture
                DrawWoodGrainStreaks(pRT, pFactory, rightRail, false);
            }

            // Small top/bottom outer edge highlight lines to sell the 3D look (thin bright strip)
            gx::SolidBrush* pEdgeHighlight = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0.92f, 0.78f, 0.60f, 0.25f), &pEdgeHighlight);
            if (pEdgeHighlight) {
                // Draw highlights as two segments (left/right) so they do NOT cross the middle pocket.
                // Top - left
                pRT->FillRectangle(
                    gx::RectF(
                        TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS,
                        TABLE_TOP - 4.0f,
                        TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS,
                        TABLE_TOP - 2.0f
                    ),
                    pEdgeHighlight
                );
                // Top - right
                pRT->FillRectangle(
                    gx::RectF(
                        TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS,
                        TABLE_TOP - 4.0f,
                        TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS,
                        TABLE_TOP - 2.0f
                    ),
                    pEdgeHighlight
                );
                // Bottom - left
                pRT->FillRectangle(
                    gx::RectF(
                        TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS,
                        TABLE_BOTTOM + 2.0f,
                        TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS,
                        TABLE_BOTTOM + 4.0f
                    ),
                    pEdgeHighlight
                );
                // Bottom - right
                pRT->FillRectangle(
                    gx::RectF(
                        TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS,
                        TABLE_BOTTOM + 2.0f,
                        TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS,
                        TABLE_BOTTOM + 4.0f
                    ),
                    pEdgeHighlight
                );
                gx::SafeRelease(&pEdgeHighlight);
            }
            /*if (pEdgeHighlight) {
                // Thin strip along inner rail edge (top)
                pRT->FillRectangle(gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP - 4.0f, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP - 2.0f), pEdgeHighlight);
                // Thin strip along inner rail edge (bottom)
                pRT->FillRectangle(gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + 2.0f, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + 4.0f), pEdgeHighlight);
                gx::SafeRelease(&pEdgeHighlight);
            }*/

            // Release gradient brushes and stops
            gx::SafeRelease(&pRailTopBrush);
            gx::SafeRelease(&pRailBottomBrush);
            gx::SafeRelease(&pRailLeftBrush);
            gx::SafeRelease(&pRailRightBrush);
            gx::SafeRelease(&pRailStops);
        }
    }

    // start gpt fallthrough final
/*// Part 1: Draw the Outer Wooden Rails (Solid Rectangles)
    gx::SolidBrush* pRailBrush = nullptr;
    pRT->CreateSolidColorBrush(CUSHION_COLOR, &pRailBrush); // Using your existing cushion color
    if (pRailBrush) {
        // Top Rails (split by middle pocket)
        pRT->FillRectangle(gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP - WOODEN_RAIL_THICKNESS, TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP), pRailBrush);
        pRT->FillRectangle(gx::RectF(TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP - WOODEN_RAIL_THICKNESS, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP), pRailBrush);
        // Bottom Rails (split by middle pocket)
        pRT->FillRectangle(gx::RectF(TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM, TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS), pRailBrush);
        pRT->FillRectangle(gx::RectF(TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM, TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM + WOODEN_RAIL_THICKNESS), pRailBrush);
        // Side Rails
        pRT->FillRectangle(gx::RectF(TABLE_LEFT - WOODEN_RAIL_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS, TABLE_LEFT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS), pRailBrush);
        pRT->FillRectangle(gx::RectF(TABLE_RIGHT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS, TABLE_RIGHT + WOODEN_RAIL_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS), pRailBrush);
        gx::SafeRelease(&pRailBrush);
    }*/
    // end gpt fallthrough final

    //newlyomitted-added

                // --- NEW: Silver rivets on wooden rails (avoid pocket mouths) ---
    {
        gx::SolidBrush* pRivetBrush = nullptr;
        gx::SolidBrush* pRivetHighlight = nullptr;
        // silver color + subtle rim shading
        pRT->CreateSolidColorBrush(gx::ColorF(0.78f, 0.78f, 0.8f, 1.0f), &pRivetBrush);
        pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.7f), &pRivetHighlight);

        if (pRivetBrush && pRivetHighlight) {
            const float rivetSpacing = 85.0f;   // distance between rivets along a rail 28.0
            const float rivetRadius = 3.0f;     // rivet radius
            const float avoidMargin = 8.0f;     // extra margin around pockets to avoid placing rivets

            // helper: return true if candidate (x,y) is too close to any pocket
            auto IsNearPocket = [&](float x, float y)->bool {
                for (int pi = 0; pi < 6; ++pi) {
                    float dx = x - pocketPositions[pi].x;
                    float dy = y - pocketPositions[pi].y;
                    float r = GetPocketVisualRadius(pi) + avoidMargin;
                    if (dx * dx + dy * dy <= r * r) return true;
                }
                return false;
            };

            // TOP rails: two segments (left and right of middle pocket)
            float topY = TABLE_TOP - (WOODEN_RAIL_THICKNESS * 0.5f);
            float seg1_start = TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            float seg1_end = TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float x = seg1_start; x <= seg1_end; x += rivetSpacing) {
                if (!IsNearPocket(x, topY)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(x, topY), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    // small highlight
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(x - rivetRadius * 0.4f, topY - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }
            float seg2_start = TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            float seg2_end = TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float x = seg2_start; x <= seg2_end; x += rivetSpacing) {
                if (!IsNearPocket(x, topY)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(x, topY), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(x - rivetRadius * 0.4f, topY - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }

            // BOTTOM rails
            float botY = TABLE_BOTTOM + (WOODEN_RAIL_THICKNESS * 0.5f);
            seg1_start = TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            seg1_end = TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float x = seg1_start; x <= seg1_end; x += rivetSpacing) {
                if (!IsNearPocket(x, botY)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(x, botY), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(x - rivetRadius * 0.4f, botY - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }
            seg2_start = TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            seg2_end = TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float x = seg2_start; x <= seg2_end; x += rivetSpacing) {
                if (!IsNearPocket(x, botY)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(x, botY), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(x - rivetRadius * 0.4f, botY - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }

            // LEFT rail (vertical)
            float leftX = TABLE_LEFT - (WOODEN_RAIL_THICKNESS * 0.5f);
            float leftStartY = TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            float leftEndY = TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float y = leftStartY; y <= leftEndY; y += rivetSpacing) {
                if (!IsNearPocket(leftX, y)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(leftX, y), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(leftX - rivetRadius * 0.4f, y - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }

            // RIGHT rail (vertical)
            float rightX = TABLE_RIGHT + (WOODEN_RAIL_THICKNESS * 0.5f);
            float rightStartY = TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + rivetSpacing * 0.5f;
            float rightEndY = TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - rivetSpacing * 0.5f;
            for (float y = rightStartY; y <= rightEndY; y += rivetSpacing) {
                if (!IsNearPocket(rightX, y)) {
                    gx::EllipseData riv = gx::Ellipse(gx::Point2F(rightX, y), rivetRadius, rivetRadius);
                    pRT->FillEllipse(&riv, pRivetBrush);
                    gx::EllipseData h = gx::Ellipse(gx::Point2F(rightX - rivetRadius * 0.4f, y - rivetRadius * 0.4f), rivetRadius * 0.45f, rivetRadius * 0.45f);
                    pRT->FillEllipse(&h, pRivetHighlight);
                }
            }
            //}

            gx::SafeRelease(&pRivetBrush);
            gx::SafeRelease(&pRivetHighlight);
        }
    }
    //}

    // Part 2: Draw the Inner Gradient Rim as 6 Polygons with Correct V-Cuts
    //const float rimWidth = 20.0f;       // Defines the thickness of the inner rim overlay 15=>20
    //const float chamferSize = 25.0f;    // Defines the size of the 45-degree V-cut

    // Create a single Gradient Stop Collection to be reused for the 3D effect
    gx::StopCollection* pStops = nullptr;
    gfx::GradientStop stops[2] = { {0.0f, Lighten(TABLE_COLOR, 1.5f)}, {1.0f, Lighten(TABLE_COLOR, 0.7f)} };
    pRT->CreateGradientStopCollection(stops, 2, &pStops);

    if (pStops) {
        // --- [+] DEFINE RIM POLYGONS AGAIN HERE (for the actual rims) ---
// This is a copy of the array used for the shadows.
        gfx::Vec2 rim_pieces[6][4] = {
            // Top Rail (Left Part) - CORRECT
            { {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS} },
            // Top Rail (Right Part) - CORRECT
            { {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS} },
            // Bottom Rail (Left Part) - CORRECT
            { {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM}, {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM} },
            // Bottom Rail (Right Part) - CORRECT
            { {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM}, {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM} },
            // Left Rail - CORRECT
            { {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE}, {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE}, {TABLE_LEFT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS}, {TABLE_LEFT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS} },
            // Right Rail - RECALCULATED AND CORRECTED
            { {TABLE_RIGHT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS}, {TABLE_RIGHT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE} }
        };
        // Define the vertices for all 6 rim/cushion polygons with CORRECTED outward-facing cuts
        // OUTWARD-facing chamfer tips: short edge is OUTSIDE (at wood), long edge is INSIDE (at felt)
                // --- FOOLPROOF FIX: Recalculated vertices for correct, non-bloated, outward-facing V-cuts ---
                // --- FOOLPROOF FIX: Recalculated vertices for REVERSED, non-bloated, outward-facing V-cuts ---
        // This version places the short edge against the rail and the long edge facing the felt.
                // --- FINAL FOOLPROOF FIX: Corrected vertices for ALL rails, including Left and Right ---
                // --- FINAL, DEFINITIVE FIX: Corrected vertices for the Right Rail ---
        /* gfx::Vec2 rim_pieces[6][4] = { //newlyomitted
            // Top Rail (Left Part) - CORRECT
            { {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS} },
            // Top Rail (Right Part) - CORRECT
            { {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_TOP}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS} },
            // Bottom Rail (Left Part) - CORRECT
            { {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_LEFT + TABLE_WIDTH / 2.f - MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM}, {TABLE_LEFT + CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM} },
            // Bottom Rail (Right Part) - CORRECT
            { {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT - CORNER_HOLE_VISUAL_RADIUS, TABLE_BOTTOM}, {TABLE_LEFT + TABLE_WIDTH / 2.f + MIDDLE_HOLE_VISUAL_RADIUS, TABLE_BOTTOM} },
            // Left Rail - CORRECT
            { {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE}, {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE}, {TABLE_LEFT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS}, {TABLE_LEFT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS} },
            // Right Rail - RECALCULATED AND CORRECTED
            { {TABLE_RIGHT, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS}, {TABLE_RIGHT, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CORNER_HOLE_VISUAL_RADIUS - CHAMFER_SIZE}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CORNER_HOLE_VISUAL_RADIUS + CHAMFER_SIZE} }
        };*/

        // --- Layer 5: Inner Rim Dropshadow (CENTROID → TABLE CENTER, single pass) ---
        // --- Uniform Outward Dropshadow for Inner Rims ---

        // --- Layer: Inner Rim Dropshadow (Uniform Outward Shadow for All Rims) ---
        /* {
            gx::SolidBrush* pShadowBrush = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0, 0, 0, 0.18f), &pShadowBrush); // Slightly stronger alpha for visibility
            if (pShadowBrush) {
                const float shadowOffset = 5.0f;   // How far to offset the shadow outward
                const float featherOffset = 10.0f; // How far to feather the shadow
                const float featherAlpha = 0.08f;  // Alpha for feathered shadow

                for (int i = 0; i < 6; ++i) {
                    // For each rim piece (4-point polygon)
                    gfx::Vec2* poly = rim_pieces[i];

                    // Compute the outward normal for this rim piece (average of edge normals)
                    float nx = 0, ny = 0;
                    for (int j = 0; j < 4; ++j) {
                        int k = (j + 1) % 4;
                        float dx = poly[k].x - poly[j].x;
                        float dy = poly[k].y - poly[j].y;
                        // Outward normal (perpendicular, right-hand rule)
                        nx += dy;
                        ny -= dx;
                    }
                    float len = sqrtf(nx * nx + ny * ny);
                    if (len < 1e-6f) { nx = 0; ny = 1; len = 1; }
                    nx /= len; ny /= len;

                    // Offset all points outward for shadow
                    gfx::Vec2 shadowPoly[4];
                    for (int j = 0; j < 4; ++j) {
                        shadowPoly[j].x = poly[j].x + nx * shadowOffset;
                        shadowPoly[j].y = poly[j].y + ny * shadowOffset;
                    }

                    // Draw the shadow polygon
                    gx::PathGeometry* pShadowGeom = nullptr;
                    pFactory->CreatePathGeometry(&pShadowGeom);
                    if (pShadowGeom) {
                        gx::GeometrySink* sink = nullptr;
                        if (gx::Succeeded(pShadowGeom->Open(&sink))) {
                            sink->BeginFigure(shadowPoly[0], gx::FIGURE_BEGIN_FILLED);
                            sink->AddLines(&shadowPoly[1], 3);
                            sink->EndFigure(gx::FIGURE_END_CLOSED);
                            sink->Close();
                        }
                        gx::SafeRelease(&sink);
                        pRT->FillGeometry(pShadowGeom, pShadowBrush);
                        gx::SafeRelease(&pShadowGeom);
                    }

                    // Feathered shadow (softer, further out, lighter alpha)
                    gfx::Vec2 featherPoly[4];
                    for (int j = 0; j < 4; ++j) {
                        featherPoly[j].x = poly[j].x + nx * featherOffset;
                        featherPoly[j].y = poly[j].y + ny * featherOffset;
                    }
                    gx::SolidBrush* pFeatherBrush = nullptr;
                    pRT->CreateSolidColorBrush(gx::ColorF(0, 0, 0, featherAlpha), &pFeatherBrush);
                    if (pFeatherBrush) {
                        gx::PathGeometry* pFeatherGeom = nullptr;
                        pFactory->CreatePathGeometry(&pFeatherGeom);
                        if (pFeatherGeom) {
                            gx::GeometrySink* sink = nullptr;
                            if (gx::Succeeded(pFeatherGeom->Open(&sink))) {
                                sink->BeginFigure(featherPoly[0], gx::FIGURE_BEGIN_FILLED);
                                sink->AddLines(&featherPoly[1], 3);
                                sink->EndFigure(gx::FIGURE_END_CLOSED);
                                sink->Close();
                            }
                            gx::SafeRelease(&sink);
                            pRT->FillGeometry(pFeatherGeom, pFeatherBrush);
                            gx::SafeRelease(&pFeatherGeom);
                        }
                        gx::SafeRelease(&pFeatherBrush);
                    }
                }
                gx::SafeRelease(&pShadowBrush);
            }
        }*/
        // --- Layer 5: Inner Rim Dropshadow (soft, chamfered, inward only) ---
        // 3-layer hand-painted soft shadow, pure vector, no bitmap, no blur effect
        {
            gx::SolidBrush* pShadowBrush = nullptr;
            pRT->CreateSolidColorBrush(gx::ColorF(0.0f, 0.0f, 0.0f, 0.0f), &pShadowBrush);

            if (pShadowBrush)
            {
                // Hard-coded inward directions (unit vectors pointing toward table center)
                const gfx::Vec2 inwardDir[6] = {
                    { 0.0f,  1.0f },  // top-left rail
                    { 0.0f,  1.0f },  // top-right rail
                    { 0.0f, -1.0f },  // bottom-left rail
                    { 0.0f, -1.0f },  // bottom-right rail
                    { 1.0f,  0.0f },  // left rail
                    {-1.0f,  0.0f }   // right rail
                };

                // 3-layer soft shadow — farther = lighter & larger offset
                const float offsets[3] = { 10.0f, 6.0f, 3.0f };   // far → near
                const float alphas[3] = { 0.11f, 0.22f, 0.38f };  // far → near (not overly dark)

                for (int layer = 0; layer < 3; ++layer)               // draw far layer first
                {
                    float offset = offsets[layer];
                    float alpha = alphas[layer];
                    pShadowBrush->SetColor(gx::ColorF(0.0f, 0.0f, 0.0f, alpha));

                    for (int i = 0; i < 6; ++i)
                    {
                        gfx::Vec2* base = rim_pieces[i];
                        float dx = inwardDir[i].x * offset;
                        float dy = inwardDir[i].y * offset;

                        gfx::Vec2 shadowPoly[4] = {
                            { base[0].x + dx, base[0].y + dy },
                            { base[1].x + dx, base[1].y + dy },
                            { base[2].x + dx, base[2].y + dy },
                            { base[3].x + dx, base[3].y + dy }
                        };

                        gx::PathGeometry* pGeom = nullptr;
                        if (gx::Succeeded(pFactory->CreatePathGeometry(&pGeom)) && pGeom)
                        {
                            gx::GeometrySink* pSink = nullptr;
                            if (gx::Succeeded(pGeom->Open(&pSink)) && pSink)
                            {
                                pSink->BeginFigure(shadowPoly[0], gx::FIGURE_BEGIN_FILLED);
                                pSink->AddLines(&shadowPoly[1], 3);
                                pSink->EndFigure(gx::FIGURE_END_CLOSED);
                                pSink->Close();
                            }
                            gx::SafeRelease(&pSink);
                            pRT->FillGeometry(pGeom, pShadowBrush);
                            gx::SafeRelease(&pGeom);
                        }
                    }
                }
                gx::SafeRelease(&pShadowBrush);
            }
        }


        // Draw the actual rim geometry as before, on top of the shadow


        // Create a unique gradient brush for each of the 4 orientations
        gx::LinearBrush* pTopBrush = nullptr, * pBottomBrush = nullptr, * pLeftBrush = nullptr, * pRightBrush = nullptr;
        pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ 0, TABLE_TOP }, { 0, TABLE_TOP + INNER_RIM_THICKNESS }), pStops, &pTopBrush);
        pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ 0, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { 0, TABLE_BOTTOM }), pStops, &pBottomBrush);
        pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ TABLE_LEFT, 0 }, { TABLE_LEFT + INNER_RIM_THICKNESS, 0 }), pStops, &pLeftBrush);
        pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ TABLE_RIGHT - INNER_RIM_THICKNESS, 0 }, { TABLE_RIGHT, 0 }), pStops, &pRightBrush);

        gx::LinearBrush* brushes[] = { pTopBrush, pTopBrush, pBottomBrush, pBottomBrush, pLeftBrush, pRightBrush };

        // Draw each rim piece as a filled polygon with its corresponding gradient
        for (int i = 0; i < 6; ++i) {
            if (!brushes[i]) continue;
            gx::PathGeometry* pPath = nullptr;
            pFactory->CreatePathGeometry(&pPath);
            if (pPath) {
                gx::GeometrySink* pSink = nullptr;
                if (gx::Succeeded(pPath->Open(&pSink))) {
                    pSink->BeginFigure(rim_pieces[i][0], gx::FIGURE_BEGIN_FILLED);
                    pSink->AddLines(&rim_pieces[i][1], 3);
                    pSink->EndFigure(gx::FIGURE_END_CLOSED);
                    pSink->Close();
                }
                gx::SafeRelease(&pSink);
                pRT->FillGeometry(pPath, brushes[i]);
                gx::SafeRelease(&pPath);
            }
        }

        // --- [+] FIX: Create a new, dedicated SILVER gradient for liners ---
        gx::StopCollection* pSilverStops = nullptr;
        gfx::GradientStop silverStops[3] = {
            { 0.0f, gx::ColorF(gx::ColorF::White, 0.8f) },
            { 0.5f, gx::ColorF(gx::ColorF::Silver, 0.9f) },
            { 1.0f, gx::ColorF(gx::ColorF::Gray, 0.8f) }
        };
        pRT->CreateGradientStopCollection(silverStops, 3, &pSilverStops);

        gx::LinearBrush* pSilverTopBrush = nullptr, * pSilverBottomBrush = nullptr, * pSilverLeftBrush = nullptr, * pSilverRightBrush = nullptr;
        if (pSilverStops) {
            pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ 0, TABLE_TOP - 5.0f }, { 0, TABLE_TOP + 5.0f }), pSilverStops, &pSilverTopBrush);
            pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ 0, TABLE_BOTTOM + 5.0f }, { 0, TABLE_BOTTOM - 5.0f }), pSilverStops, &pSilverBottomBrush);
            pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ TABLE_LEFT - 5.0f, 0 }, { TABLE_LEFT + 5.0f, 0 }), pSilverStops, &pSilverLeftBrush);
            pRT->CreateLinearGradientBrush(gx::LinearGradientBrushProperties_({ TABLE_RIGHT + 5.0f, 0 }, { TABLE_RIGHT - 5.0f, 0 }), pSilverStops, &pSilverRightBrush);
        }

        // --- Layer 5.5: Silver Pocket Liners ---
// [+] Draw silver gradient borders around the pocket openings, using the same rim brushes for consistency.
        const float silverBorderThickness = 3.0f;
        for (int i = 0; i < 6; ++i) {
            float radius = (i == 1 || i == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
            // Draw the ellipse slightly larger than the black hole
            float drawRadius = radius + silverBorderThickness / 2.0f;
            gx::EllipseData silverEllipse = gx::Ellipse(pocketPositions[i], drawRadius, drawRadius);

            // Pick the appropriate gradient brush based on the pocket's location
            gx::Brush* pSilverBrush = nullptr;
            // [+] FIX: Use the new SILVER brushes
            if (i == 1) pSilverBrush = pSilverTopBrush; // Top-Middle
            else if (i == 4) pSilverBrush = pSilverBottomBrush; // Bottom-Middle
            else if (i == 0 || i == 3) pSilverBrush = pSilverLeftBrush; // Left-Side
            else pSilverBrush = pSilverRightBrush; // Right-Side

            if (pSilverBrush) {
                pRT->DrawEllipse(silverEllipse, pSilverBrush, silverBorderThickness);
            }
        }
        // --- End Silver Pocket Liners ---

        // FIX: Release all the new silver brushes and stops
        gx::SafeRelease(&pSilverTopBrush);
        gx::SafeRelease(&pSilverBottomBrush);
        gx::SafeRelease(&pSilverLeftBrush);
        gx::SafeRelease(&pSilverRightBrush);
        gx::SafeRelease(&pSilverStops);

        gx::SafeRelease(&pTopBrush); gx::SafeRelease(&pBottomBrush); gx::SafeRelease(&pLeftBrush); gx::SafeRelease(&pRightBrush);
        gx::SafeRelease(&pStops);
    }

    // --- Layer 6: Headstring and Kitchen Arc ---
// This is drawn on top of the felt (delimited by inner rim).
    gx::SolidBrush* pLineBrush = nullptr;
    pRT->CreateSolidColorBrush(gx::ColorF(0.4235f, 0.5647f, 0.1765f, 1.0f), &pLineBrush);
    if (pLineBrush) {
        pRT->DrawLine(
            gx::Point2F(HEADSTRING_X, TABLE_TOP + INNER_RIM_THICKNESS),
            gx::Point2F(HEADSTRING_X, TABLE_BOTTOM - INNER_RIM_THICKNESS),
            pLineBrush,
            1.0f
        );

        // This is your original, preserved kitchen semicircle code.
        gx::PathGeometry* pGeometry = nullptr;
        gx::HR hr = pFactory->CreatePathGeometry(&pGeometry);
        if (gx::Succeeded(hr) && pGeometry)
        {
            gx::GeometrySink* pSink = nullptr;
            hr = pGeometry->Open(&pSink);
            if (gx::Succeeded(hr) && pSink)
            {
                float radius = 60.0f;
                gfx::Vec2 center = gx::Point2F(HEADSTRING_X, (TABLE_TOP + TABLE_BOTTOM) / 2.0f);
                gfx::Vec2 startPoint = gx::Point2F(center.x, center.y - radius);
                pSink->BeginFigure(startPoint, gx::FIGURE_BEGIN_HOLLOW);
                gx::ArcSegment arc = {};
                arc.point = gx::Point2F(center.x, center.y + radius);
                arc.size = gx::SizeF(radius, radius);
                arc.rotationAngle = 0.0f;
                arc.sweepDirection = gx::SWEEP_DIRECTION_COUNTER_CLOCKWISE;
                arc.arcSize = gx::ARC_SIZE_SMALL;
                pSink->AddArc(&arc);
                pSink->EndFigure(gx::FIGURE_END_OPEN);
                pSink->Close();
                gx::SafeRelease(&pSink);

                pRT->DrawGeometry(pGeometry, pLineBrush, 1.5f);
            }
            gx::SafeRelease(&pGeometry);
        }
        gx::SafeRelease(&pLineBrush);
    }
}

} // namespace render
