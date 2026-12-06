// =============================================================================
//  AimRenderer.cpp - ported from your V76 drawing code (DrawAimingAids).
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

void AimRenderer::DrawAimingAids(gx::Canvas* pRT) {
    // [+] FIX: Support AI visualization for both P1 and P2 in Demo Mode
    bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);

    // Determine if aiming aids should be drawn for humans.
    bool isHumanInteracting = (!isAITurn) &&
        (currentGameState == PLAYER1_TURN || currentGameState == PLAYER2_TURN ||
            currentGameState == BREAKING || currentGameState == AIMING ||
            currentGameState == CHOOSING_POCKET_P1 || currentGameState == CHOOSING_POCKET_P2);

    // FOOLPROOF FIX: This is the new condition to show the AI's aim.
    bool isAiVisualizingShot = (isAITurn && aiIsDisplayingAim);

    // --- MODIFIED: Allow drawing if Debug Mode is ON, even if not strictly "aiming" state ---
    if (!isHumanInteracting && !isAiVisualizingShot && !g_debugMode) {
        return;
    }
    // ---------------------------------------------------------------------------------------

    Ball* cueBall = GetCueBall();
    if (!cueBall || cueBall->isPocketed) return;

    // --- Brush and Style Creation (No changes here) ---
    gx::SolidBrush* pBrush = nullptr;
    gx::SolidBrush* pGhostBrush = nullptr;
    gx::StrokeStyleObj* pDashedStyle = nullptr;
    gx::SolidBrush* pCueBrush = nullptr;
    gx::SolidBrush* pReflectBrush = nullptr;
    gx::SolidBrush* pCyanBrush = nullptr;
    gx::SolidBrush* pPurpleBrush = nullptr;
    pRT->CreateSolidColorBrush(AIM_LINE_COLOR, &pBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::White, 0.5f), &pGhostBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(0.6f, 0.4f, 0.2f), &pCueBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::LightCyan, 0.6f), &pReflectBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Cyan), &pCyanBrush);
    pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Purple), &pPurpleBrush);
    if (pFactory) {
        gx::StrokeStyleProperties strokeProps = gx::StrokeStyleProperties_();
        strokeProps.dashStyle = gx::DASH_STYLE_DASH;
        pFactory->CreateStrokeStyle(&strokeProps, nullptr, 0, &pDashedStyle);
    }
    // --- End Brush Creation ---

// --- FOOLPROOF FIX: Use the AI's planned angle and power for drawing ---
    float angleToDraw = cueAngle;
    float powerToDraw = shotPower;

    if (isAiVisualizingShot) {
        // When the AI is showing its aim, force the drawing to use its planned shot details.
        angleToDraw = aiPlannedShotDetails.angle;
        powerToDraw = aiPlannedShotDetails.power;
    }

    // --- BUG FIX: Account for English Squirt (Deflection) ---
    // English (Spin) alters the initial travel trajectory of the cue ball.
    // We must predict this squirt so ALL aiming aids align perfectly with the actual physics.
    float def_pwr = (powerToDraw > 0.1f) ? powerToDraw : 10.0f;
    float def_sX = isAiVisualizingShot ? aiPlannedShotDetails.spinX : cueSpinX;
    float def_sY = isAiVisualizingShot ? aiPlannedShotDetails.spinY : cueSpinY;

    float rawCosA = cosf(angleToDraw);
    float rawSinA = sinf(angleToDraw);

    float def_Vx = rawCosA * def_pwr + rawCosA * def_sY * 0.5f + rawSinA * def_sX * 0.5f;
    float def_Vy = rawSinA * def_pwr + rawSinA * def_sY * 0.5f - rawCosA * def_sX * 0.5f;

    float trueAimAngle = atan2f(def_Vy, def_Vx);
    // --- End Squirt Fix ---

  //=========================================================================================
  // [+] KIBITZER / DEBUG MODE IMPLEMENTATION
  //=========================================================================================
    if (g_debugMode && (shotPower > 0.0f || isAiVisualizingShot)) {
        // 1. Create a local simulation of the table state
        std::vector<Ball> simBalls = balls;
        Ball* simCue = nullptr;
        for (auto& b : simBalls) { if (b.id == 0) simCue = &b; }

        float simSpinX = def_sX;
        float simSpinY = def_sY;

        // 2. Apply the shot to the simulated cue ball
        if (simCue) {
            // --- BUG FIX: Use def_Vx/def_Vy so Kibitzer doesn't glitch sideways when power is 0 ---
            simCue->vx = def_Vx;
            simCue->vy = def_Vy;
        }

        // 3. Trajectory Recording
        std::map<int, std::vector<gfx::Vec2>> trajectories;
        for (const auto& b : simBalls) {
            if (!b.isPocketed) trajectories[b.id].push_back(gx::Point2F(b.x, b.y));
        }

        // 4. Run Physics Simulation Loop (Discrete steps)
        const int SIM_STEPS = 240;

        for (int step = 0; step < SIM_STEPS; ++step) {
            bool anyMoving = false;

            for (auto& b : simBalls) {
                if (b.isPocketed) continue;
                b.x += b.vx;
                b.y += b.vy;
                b.vx *= FRICTION;
                b.vy *= FRICTION;
                if (GetDistanceSq(b.vx, b.vy, 0, 0) > MIN_VELOCITY_SQ) anyMoving = true;

                if (step % 3 == 0) {
                    trajectories[b.id].push_back(gx::Point2F(b.x, b.y));
                }
            }

            if (!anyMoving) break;

            // Accurate Kibitzer Physics (Replaces crude bounding box)
            for (auto& b : simBalls) {
                if (b.isPocketed) continue;

                // Accurate pocket check using masks
                bool pocketed = false;
                for (int p = 0; p < 6; ++p) {
                    if (IsBallTouchingPocketMask_(b, p)) {
                        b.isPocketed = true;
                        b.vx = 0; b.vy = 0;
                        trajectories[b.id].push_back(gx::Point2F(b.x, b.y));
                        pocketed = true;
                        break;
                    }
                }
                if (pocketed) continue;

                // Accurate 12-segment rim collision
                gfx::Vec2 vertices[12] = {
                    { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE }, { TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS },
                    { TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE },
                    { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE }, { TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS },
                    { TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE },
                    { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 },
                    { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }
                };
                gfx::Vec2 segments[12][2] = {
                    { vertices[1], vertices[2] }, { vertices[2], vertices[3] },
                    { vertices[3], vertices[11] }, { vertices[11], vertices[10] },
                    { vertices[10], vertices[4] }, { vertices[4], vertices[5] },
                    { vertices[5], vertices[6] }, { vertices[6], vertices[7] },
                    { vertices[7], vertices[9] }, { vertices[9], vertices[8] },
                    { vertices[8], vertices[0] }, { vertices[0], vertices[1] }
                };

                for (int j = 0; j < 12; ++j) {
                    gfx::Vec2 p1 = segments[j][0];
                    gfx::Vec2 p2 = segments[j][1];
                    float distSq = PointToLineSegmentDistanceSq(gx::Point2F(b.x, b.y), p1, p2);

                    if (distSq < BALL_RADIUS * BALL_RADIUS) {
                        float segDx = p2.x - p1.x, segDy = p2.y - p1.y;
                        float normalX = -segDy, normalY = segDx;
                        float normalLen = sqrtf(normalX * normalX + normalY * normalY);
                        if (normalLen > 1e-6f) { normalX /= normalLen; normalY /= normalLen; }

                        float dot = b.vx * normalX + b.vy * normalY;
                        if (dot < 0.0f) { // Only bounce if moving into the wall
                            b.vx -= 2 * dot * normalX;
                            b.vy -= 2 * dot * normalY;
                            b.x += normalX * (BALL_RADIUS - sqrtf(distSq));
                            b.y += normalY * (BALL_RADIUS - sqrtf(distSq));

                            // --- BUG FIX: Apply Spin Decay on Wall Hit for Parity ---
                            if (b.id == 0) {
                                if (b.x <= TABLE_LEFT + BALL_RADIUS || b.x >= TABLE_RIGHT - BALL_RADIUS) { b.vy += simSpinX * b.vx * 0.05f; }
                                if (b.y <= TABLE_TOP + BALL_RADIUS || b.y >= TABLE_BOTTOM - BALL_RADIUS) { b.vx -= simSpinY * b.vy * 0.05f; }
                                simSpinX *= 0.7f; simSpinY *= 0.7f;
                            }
                        }
                        break;
                    }
                }
            }

            for (size_t i = 0; i < simBalls.size(); ++i) {
                for (size_t j = i + 1; j < simBalls.size(); ++j) {
                    Ball& b1 = simBalls[i];
                    Ball& b2 = simBalls[j];
                    if (b1.isPocketed || b2.isPocketed) continue;

                    float dx = b2.x - b1.x; float dy = b2.y - b1.y;
                    float distSq = dx * dx + dy * dy;
                    float minDist = BALL_RADIUS * 2.0f;

                    if (distSq > 1e-6f && distSq < minDist * minDist) {
                        float dist = sqrtf(distSq);

                        // --- BUG FIX: Match Exact Time-Of-Impact (CCD) Normal from Main Engine ---
                        float rvx = b1.vx - b2.vx;
                        float rvy = b1.vy - b2.vy;

                        // [+] ULTIMATE PHYSICS FIX: Reverse the FRICTION multiplier for Kibitzer Parity
                        float true_rvx = rvx / FRICTION;
                        float true_rvy = rvy / FRICTION;
                        float start_dx = dx + true_rvx;
                        float start_dy = dy + true_rvy;
                        float B_true = dx * true_rvx + dy * true_rvy;

                        if (B_true <= 0.0f && (start_dx * start_dx + start_dy * start_dy < minDist * minDist)) {
                            continue;
                        }

                        float rvSq = true_rvx * true_rvx + true_rvy * true_rvy;
                        float nx, ny;

                        if (rvSq > 1e-6f) {
                            float A = rvSq;
                            float C = distSq - minDist * minDist;
                            float discriminant = B_true * B_true - A * C;

                            if (discriminant > 0.0f) {
                                float t = (-B_true + sqrtf(discriminant)) / A;
                                float exactDx = dx + true_rvx * t;
                                float exactDy = dy + true_rvy * t;
                                float exactDist = sqrtf(exactDx * exactDx + exactDy * exactDy);
                                if (exactDist > 1e-6f) {
                                    nx = exactDx / exactDist;
                                    ny = exactDy / exactDist;
                                }
                                else { nx = dx / dist; ny = dy / dist; }
                            }
                            else { nx = dx / dist; ny = dy / dist; }
                        }
                        else { nx = dx / dist; ny = dy / dist; }

                        float overlap = minDist - dist;
                        b1.x -= overlap * 0.5f * nx; b1.y -= overlap * 0.5f * ny;
                        b2.x += overlap * 0.5f * nx; b2.y += overlap * 0.5f * ny;

                        float velAlongNormal = rvx * nx + rvy * ny;

                        if (velAlongNormal > 0) {
                            float impulse = velAlongNormal;
                            b1.vx -= impulse * nx; b1.vy -= impulse * ny;
                            b2.vx += impulse * nx; b2.vy += impulse * ny;

                            // --- BUG FIX: Apply English Throw Physics for Parity ---
                            if (b1.id == 0 || b2.id == 0) {
                                float spinEffectFactor = 0.08f;
                                b1.vx += (simSpinY * ny - simSpinX * nx) * spinEffectFactor;
                                b1.vy += (simSpinY * nx + simSpinX * ny) * spinEffectFactor;
                                b2.vx -= (simSpinY * ny - simSpinX * nx) * spinEffectFactor;
                                b2.vy -= (simSpinY * nx + simSpinX * ny) * spinEffectFactor;
                                simSpinX *= 0.85f; simSpinY *= 0.85f;
                            }
                        }
                    }
                }
            }

            /*for (auto& b : simBalls) {
                if (b.isPocketed) continue;
                for (int p = 0; p < 6; ++p) {
                    if (GetDistanceSq(b.x, b.y, pocketPositions[p].x, pocketPositions[p].y) < CORNER_HOLE_VISUAL_RADIUS * CORNER_HOLE_VISUAL_RADIUS) {
                        b.isPocketed = true;
                        b.vx = 0; b.vy = 0;
                        trajectories[b.id].push_back(gx::Point2F(b.x, b.y));
                    }
                }
            }*/
        }

        // 5. Draw the Trajectories
        gx::SolidBrush* pDebugLineBrush = nullptr;
        pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Lime, 0.6f), &pDebugLineBrush);

        if (pDebugLineBrush) {
            for (auto const& [ballId, points] : trajectories) {
                if (points.size() < 2) continue;

                if (ballId == 0) pDebugLineBrush->SetColor(gx::ColorF(gx::ColorF::White, 0.8f));
                else pDebugLineBrush->SetColor(GetBallColor(ballId));
                pDebugLineBrush->SetOpacity(0.6f);

                for (size_t i = 0; i < points.size() - 1; ++i) {
                    pRT->DrawLine(points[i], points[i + 1], pDebugLineBrush, 1.5f);
                }

                gfx::Vec2 endPos = points.back();
                gfx::Vec2 startPos = points.front();
                if (GetDistanceSq(startPos.x, startPos.y, endPos.x, endPos.y) > 10.0f) {
                    gx::EllipseData endCircle = gx::Ellipse(endPos, BALL_RADIUS, BALL_RADIUS);
                    bool endedInPocket = false;
                    for (int p = 0; p < 6; ++p) {
                        if (GetDistanceSq(endPos.x, endPos.y, pocketPositions[p].x, pocketPositions[p].y) < CORNER_HOLE_VISUAL_RADIUS * CORNER_HOLE_VISUAL_RADIUS) {
                            endedInPocket = true; break;
                        }
                    }

                    if (endedInPocket) {
                        pDebugLineBrush->SetOpacity(0.3f);
                        pRT->FillEllipse(&endCircle, pDebugLineBrush);
                        pDebugLineBrush->SetOpacity(1.0f);
                        pRT->DrawEllipse(&endCircle, pDebugLineBrush, 1.0f);
                    }
                    else {
                        pDebugLineBrush->SetOpacity(0.4f);
                        pRT->DrawEllipse(&endCircle, pDebugLineBrush, 1.0f);
                    }
                }
            }
            gx::SafeRelease(&pDebugLineBrush);
        }
    }
    //=========================================================================================
    // [-] END KIBITZER MODE
    //=========================================================================================

// --- Projection Line Calculation ---
    float cosA = cosf(trueAimAngle); // --- FIX: Use trueAimAngle to account for English Squirt ---
    float sinA = sinf(trueAimAngle);
    float rayLength = TABLE_WIDTH + TABLE_HEIGHT;
    gfx::Vec2 rayStart = gx::Point2F(cueBall->x, cueBall->y);
    gfx::Vec2 rayEnd = gx::Point2F(rayStart.x + cosA * rayLength, rayStart.y + sinA * rayLength);

    // Find the first ball hit by the aiming ray
    Ball* hitBall = nullptr;
    float firstHitDistSq = -1.0f;
    gfx::Vec2 ballCollisionPoint = { 0, 0 };
    gfx::Vec2 ghostBallPosForHit = { 0, 0 };

    hitBall = FindFirstHitBall(rayStart, trueAimAngle, firstHitDistSq); // --- FIX: Use trueAimAngle ---
    //hitBall = FindFirstHitBall(rayStart, cueAngle, firstHitDistSq);
    if (hitBall) {
        float collisionDist = sqrtf(firstHitDistSq);
        ballCollisionPoint = gx::Point2F(rayStart.x + cosA * collisionDist, rayStart.y + sinA * collisionDist);
        ghostBallPosForHit = gx::Point2F(hitBall->x - cosA * BALL_RADIUS, hitBall->y - sinA * BALL_RADIUS);
    }

    if (!g_isPracticeMode && hitBall && IsWrongTargetForCurrentPlayer(hitBall)) {
        gx::SolidBrush* pOverlayFill = nullptr;
        gx::SolidBrush* pOverlayRed = nullptr;
        gx::SolidBrush* pOverlaySpec = nullptr;

        gx::HR hr1 = pRT->CreateSolidColorBrush(gx::ColorF(0, 0, 0, 0.55f), &pOverlayFill);
        gx::HR hr2 = pRT->CreateSolidColorBrush(gx::ColorF(gx::ColorF::Red, 0.98f), &pOverlayRed);
        gx::HR hr3 = pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.9f), &pOverlaySpec);

        if (gx::Succeeded(hr1) && gx::Succeeded(hr2) && gx::Succeeded(hr3) && pOverlayFill && pOverlayRed && pOverlaySpec) {
            gx::EllipseData outlineEllipse = gx::Ellipse(gx::Point2F(hitBall->x, hitBall->y),
                BALL_RADIUS + 3.0f, BALL_RADIUS + 3.0f);
            pRT->DrawEllipse(&outlineEllipse, pOverlayRed, 2.6f);

            const wchar_t* overlayText = L"WRONG BALL";
            const uint32_t overlayLen = (uint32_t)wcslen(overlayText);
            float txtW = 92.0f;
            float txtH = 20.0f;
            gfx::Rect textRect = gx::RectF(
                hitBall->x - txtW / 2.0f,
                hitBall->y - BALL_RADIUS - txtH - 6.0f,
                hitBall->x + txtW / 2.0f,
                hitBall->y - BALL_RADIUS - 6.0f
            );

            gx::RoundedRectData backdrop = gx::RoundedRect(textRect, 4.0f, 4.0f);
            pRT->FillRoundedRectangle(&backdrop, pOverlayFill);
            pRT->DrawRoundedRectangle(&backdrop, pOverlayRed, 1.2f);

            if (pTextFormat) {
                gx::TextFormatObj* pLocalFormat = nullptr;
                if (pDWriteFactory) {
                    if (gx::Succeeded(pDWriteFactory->CreateTextFormat(
                        L"Segoe UI", NULL, gx::FONT_WEIGHT_BOLD, gx::FONT_STYLE_NORMAL, gx::FONT_STRETCH_NORMAL,
                        12.0f, L"en-us", &pLocalFormat)))
                    {
                        pLocalFormat->SetTextAlignment(gx::TEXT_ALIGNMENT_CENTER);
                        pLocalFormat->SetParagraphAlignment(gx::PARAGRAPH_ALIGNMENT_CENTER);
                    }
                }

                gx::TextFormatObj* pUseFmt = pLocalFormat ? pLocalFormat : pTextFormat;
                pRT->DrawTextW(overlayText, overlayLen, pUseFmt, &textRect, pOverlayRed);

                gx::SafeRelease(&pLocalFormat);
            }

            gx::EllipseData spec = gx::Ellipse(gx::Point2F(hitBall->x + 6.0f, hitBall->y - BALL_RADIUS - 6.0f),
                2.0f, 2.0f);
            pRT->FillEllipse(&spec, pOverlaySpec);
        }

        gx::SafeRelease(&pOverlayFill);
        gx::SafeRelease(&pOverlayRed);
        gx::SafeRelease(&pOverlaySpec);
    }

    gfx::Vec2 railHitPoint = rayEnd;
    float minRailDistSq = rayLength * rayLength;
    int hitRailIndex = -1; // 0:Left, 1:Right, 2:Top, 3:Bottom

    const float rimLeft = TABLE_LEFT + INNER_RIM_THICKNESS;
    const float rimRight = TABLE_RIGHT - INNER_RIM_THICKNESS;
    const float rimTop = TABLE_TOP + INNER_RIM_THICKNESS;
    const float rimBottom = TABLE_BOTTOM - INNER_RIM_THICKNESS;

    gfx::Vec2 currentIntersection;
    const float gapMargin = 6.0f;

    // LEFT inner rim
    {
        gfx::Vec2 segA = gx::Point2F(rimLeft, rimTop + CORNER_HOLE_VISUAL_RADIUS + gapMargin);
        gfx::Vec2 segB = gx::Point2F(rimLeft, rimBottom - CORNER_HOLE_VISUAL_RADIUS - gapMargin);
        if (segB.y > segA.y) {
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 0; }
            }
        }
    }

    // RIGHT inner rim
    {
        gfx::Vec2 segA = gx::Point2F(rimRight, rimTop + CORNER_HOLE_VISUAL_RADIUS + gapMargin);
        gfx::Vec2 segB = gx::Point2F(rimRight, rimBottom - CORNER_HOLE_VISUAL_RADIUS - gapMargin);
        if (segB.y > segA.y) {
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 1; }
            }
        }
    }

    // TOP inner rim
    {
        float midX = pocketPositions[1].x;
        float midRadius = GetPocketVisualRadius(1);
        float leftStartX = rimLeft + CORNER_HOLE_VISUAL_RADIUS + gapMargin;
        float leftEndX = midX - midRadius - gapMargin;
        if (leftEndX > leftStartX) {
            gfx::Vec2 segA = gx::Point2F(leftStartX, rimTop);
            gfx::Vec2 segB = gx::Point2F(leftEndX, rimTop);
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 2; }
            }
        }

        float rightStartX = midX + midRadius + gapMargin;
        float rightEndX = rimRight - CORNER_HOLE_VISUAL_RADIUS - gapMargin;
        if (rightEndX > rightStartX) {
            gfx::Vec2 segA = gx::Point2F(rightStartX, rimTop);
            gfx::Vec2 segB = gx::Point2F(rightEndX, rimTop);
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 2; }
            }
        }
    }

    // BOTTOM inner rim
    {
        float midX = pocketPositions[4].x;
        float midRadius = GetPocketVisualRadius(4);
        float leftStartX = rimLeft + CORNER_HOLE_VISUAL_RADIUS + gapMargin;
        float leftEndX = midX - midRadius - gapMargin;
        if (leftEndX > leftStartX) {
            gfx::Vec2 segA = gx::Point2F(leftStartX, rimBottom);
            gfx::Vec2 segB = gx::Point2F(leftEndX, rimBottom);
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 3; }
            }
        }

        float rightStartX = midX + midRadius + gapMargin;
        float rightEndX = rimRight - CORNER_HOLE_VISUAL_RADIUS - gapMargin;
        if (rightEndX > rightStartX) {
            gfx::Vec2 segA = gx::Point2F(rightStartX, rimBottom);
            gfx::Vec2 segB = gx::Point2F(rightEndX, rimBottom);
            if (LineSegmentIntersection(rayStart, rayEnd, segA, segB, currentIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, currentIntersection.x, currentIntersection.y);
                if (distSq < minRailDistSq) { minRailDistSq = distSq; railHitPoint = currentIntersection; hitRailIndex = 3; }
            }
        }
    }

    // Fallback bounds
    if (railHitPoint.x == rayEnd.x && railHitPoint.y == rayEnd.y) {
        gfx::Vec2 edgeA[4] = { { TABLE_LEFT,  TABLE_TOP }, { TABLE_RIGHT, TABLE_TOP }, { TABLE_RIGHT, TABLE_BOTTOM }, { TABLE_LEFT,  TABLE_BOTTOM } };
        gfx::Vec2 edgeB[4] = { { TABLE_RIGHT, TABLE_TOP }, { TABLE_RIGHT, TABLE_BOTTOM }, { TABLE_LEFT,  TABLE_BOTTOM }, { TABLE_LEFT,  TABLE_TOP } };

        gfx::Vec2 tableIntersection;
        for (int ei = 0; ei < 4; ++ei) {
            if (LineSegmentIntersection(rayStart, rayEnd, edgeA[ei], edgeB[ei], tableIntersection)) {
                float distSq = GetDistanceSq(rayStart.x, rayStart.y, tableIntersection.x, tableIntersection.y);
                if (distSq < minRailDistSq) {
                    minRailDistSq = distSq;
                    railHitPoint = tableIntersection;
                    if (ei == 0) hitRailIndex = 2; // top
                    else if (ei == 1) hitRailIndex = 1; // right
                    else if (ei == 2) hitRailIndex = 3; // bottom
                    else hitRailIndex = 0; // left
                }
            }
        }
    }

    gfx::Vec2 finalLineEnd = railHitPoint;
    bool aimingAtRail = true;

    if (hitBall && firstHitDistSq < minRailDistSq) {
        finalLineEnd = ballCollisionPoint;
        aimingAtRail = false;
    }

    // Draw primary cue ball path
    pRT->DrawLine(rayStart, finalLineEnd, pBrush, 1.0f, pDashedStyle ? pDashedStyle : NULL);

    // <<< 3rd aiming aids here


    if (!aimingAtRail && hitBall) {
        gx::EllipseData ghostCue = gx::Ellipse(ballCollisionPoint, BALL_RADIUS, BALL_RADIUS);
        pRT->DrawEllipse(ghostCue, pGhostBrush, 1.0f, pDashedStyle ? pDashedStyle : NULL);

        gfx::Vec2 targetCenter = { hitBall->x, hitBall->y };
        gfx::Vec2 ghostCenter = ballCollisionPoint;

        float distToCenterSq = GetDistanceSq(ghostCenter.x, ghostCenter.y, targetCenter.x, targetCenter.y);
        //const float MAX_CONTACT_DIST_SQ = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f);
        const float MAX_CONTACT_DIST_SQ = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f) + 1.0f; // Epsilon fix for float precision

        if (distToCenterSq <= MAX_CONTACT_DIST_SQ) {


            // <<< Chevron trails goes here

            float purpleAngle = atan2f(targetCenter.y - ghostCenter.y, targetCenter.x - ghostCenter.x);
            gfx::Vec2 purpleStart = targetCenter;
            gfx::Vec2 purpleEnd = {
                purpleStart.x + cosf(purpleAngle) * rayLength,
                purpleStart.y + sinf(purpleAngle) * rayLength
            };

            float cyanAngle;
            float straightShotEpsilonSq = 0.1f;
            if (distToCenterSq < straightShotEpsilonSq) {
                cyanAngle = -1000;
            }
            else {
                gfx::Vec2 vInitial = { ghostCenter.x - rayStart.x, ghostCenter.y - rayStart.y };
                gfx::Vec2 vToTarget = { targetCenter.x - rayStart.x, targetCenter.y - rayStart.y };
                float cross_product_z = vInitial.x * vToTarget.y - vInitial.y * vToTarget.x;
                cyanAngle = (cross_product_z > 0) ? (purpleAngle - PI / 2.0f) : (purpleAngle + PI / 2.0f);
            }

            gfx::Vec2 cyanStart = ghostCenter;
            gfx::Vec2 cyanEnd = {
                cyanStart.x + cosf(cyanAngle) * rayLength,
                cyanStart.y + sinf(cyanAngle) * rayLength
            };

            pRT->DrawLine(purpleStart, purpleEnd, pPurpleBrush, 2.0f);
            if (cyanAngle > -999) {
                pRT->DrawLine(cyanStart, cyanEnd, pCyanBrush, 2.0f);
            }

        }
        // <<< Purple & Cyan logic ends here

    }
    else if (aimingAtRail && hitRailIndex != -1) {
        float reflectAngle = trueAimAngle; // --- FIX: Use trueAimAngle ---
        if (hitRailIndex == 0 || hitRailIndex == 1) {
            reflectAngle = PI - trueAimAngle;
        }
        else {
            reflectAngle = -trueAimAngle;
        }
        while (reflectAngle > PI) reflectAngle -= 2 * PI;
        while (reflectAngle <= -PI) reflectAngle += 2 * PI;

        float reflectionLength = 150.0f;
        gfx::Vec2 reflectionEnd = {
            finalLineEnd.x + cosf(reflectAngle) * reflectionLength,
            finalLineEnd.y + sinf(reflectAngle) * reflectionLength
        };
        pRT->DrawLine(finalLineEnd, reflectionEnd, pReflectBrush, 1.0f, pDashedStyle ? pDashedStyle : NULL);
    }

    // <<< 3rd aiming aids here
        // =========================================================================
        // 3RD AIMING-AID: Chevron Trail — FULLY STANDALONE
        // Has ZERO connection to Purple/Cyan. Owns every variable it uses.
        // Its own FindFirstHitBall call + own ghost-ball geometry + own physics.
        // Fires whenever a ball is on the angleToDraw ray, regardless of whether
        // the Purple/Cyan lines are shown or suppressed.
        // =========================================================================
    if (pFactory)
    {
        // --- Own independent ray-cast using trueAimAngle ----------------------
        float chv_cosA = cosf(trueAimAngle); // --- FIX: Use trueAimAngle ---
        float chv_sinA = sinf(trueAimAngle);
        float chv_hitDistSq = -1.0f;
        Ball* chv_ball = FindFirstHitBall(
            gx::Point2F(cueBall->x, cueBall->y),
            trueAimAngle, // --- FIX ---
            chv_hitDistSq);

        if (chv_ball && chv_hitDistSq >= 0.0f)
        {
            // TRUE ghost ball — solve |cue + t*dir - target| = 2r exactly.
            // FindFirstHitBall uses only 1r, so chv_hitDistSq would place the
            // ghost inside the target ball, producing the same nx/ny as the
            // purple line. Re-solving with 2r breaks that identity for cut shots.
            float chv_relX = chv_ball->x - cueBall->x;
            float chv_relY = chv_ball->y - cueBall->y;
            float chv_projFwd = chv_relX * chv_cosA + chv_relY * chv_sinA;
            float chv_dSq = chv_relX * chv_relX + chv_relY * chv_relY;
            float chv_2r = 2.0f * BALL_RADIUS;
            float chv_disc = chv_projFwd * chv_projFwd - chv_dSq + chv_2r * chv_2r;
            if (chv_disc < 0.0f) chv_disc = 0.0f;
            float chv_t = chv_projFwd - sqrtf(chv_disc); // dist to true ghost
            float chv_ghostX = cueBall->x + chv_cosA * chv_t;
            float chv_ghostY = cueBall->y + chv_sinA * chv_t;

            // Line-of-centres: from true ghost to target centre
            float chv_dx = chv_ball->x - chv_ghostX;
            float chv_dy = chv_ball->y - chv_ghostY;
            float chv_len = sqrtf(chv_dx * chv_dx + chv_dy * chv_dy);
            if (chv_len < 0.0001f) chv_len = 1.0f;
            float chv_nx = chv_dx / chv_len;
            float chv_ny = chv_dy / chv_len;

            // --- Cue-ball velocity at impact (spin factored in) ---------------
            // --- BUG FIX: Reuse accurately computed squirt velocity directly ---
            float chv_cVx = def_Vx;
            float chv_cVy = def_Vy;
            float chv_sX = def_sX; // Keep for English throw
            float chv_sY = def_sY;

            // --- Object-ball post-impact velocity (elastic + English throw) ---
            float chv_vDotN = chv_cVx * chv_nx + chv_cVy * chv_ny;
            float chv_tVx = chv_nx; // fallback: straight line-of-centres
            float chv_tVy = chv_ny;
            if (chv_vDotN > 0.0f) {
                chv_tVx = chv_vDotN * chv_nx;
                chv_tVy = chv_vDotN * chv_ny;
                // English throw — identical constant to CheckCollisions
                const float kSpin = 0.08f;
                chv_tVx -= (chv_sY * chv_ny - chv_sX * chv_nx) * kSpin;
                chv_tVy -= (chv_sY * chv_nx + chv_sX * chv_ny) * kSpin;
            }

            float chv_tLen = sqrtf(chv_tVx * chv_tVx + chv_tVy * chv_tVy);
            if (chv_tLen < 0.0001f) chv_tLen = 1.0f;
            float chv_dirX = chv_tVx / chv_tLen;
            float chv_dirY = chv_tVy / chv_tLen;

            // --- Raycast: clip to nearest rail then nearest pocket mouth ------
            gfx::Vec2 chv_start = { chv_ball->x, chv_ball->y };
            float chv_maxD = 2000.0f;
            gfx::Vec2 chv_far = { chv_start.x + chv_dirX * chv_maxD,
                                        chv_start.y + chv_dirY * chv_maxD };
            gfx::Vec2 chv_railPt;
            if (FindFirstRailIntersection(chv_start, chv_far, chv_railPt))
                chv_maxD = GetDistance(chv_start.x, chv_start.y,
                    chv_railPt.x, chv_railPt.y);

            for (int p = 0; p < 6; ++p) {
                float bx = pocketPositions[p].x - chv_start.x;
                float by = pocketPositions[p].y - chv_start.y;
                float proj = bx * chv_dirX + by * chv_dirY;
                if (proj > 0.0f && proj < chv_maxD) {
                    float cx = chv_start.x + proj * chv_dirX;
                    float cy = chv_start.y + proj * chv_dirY;
                    float r = GetPocketVisualRadius(p);
                    if (GetDistanceSq(pocketPositions[p].x, pocketPositions[p].y,
                        cx, cy) < r * r)
                        chv_maxD = std::max(0.0f, std::min(chv_maxD, proj));
                }
            }
            chv_maxD = std::max(chv_maxD, 60.0f);

            // --- Animated chevron draw ----------------------------------------
            static unsigned long  chv_t0 = static_cast<unsigned long>(nowMs);
            const  float  chv_spacing = 32.0f;
            const  float  chv_sweep = 12.0f;
            const  float  chv_halfW = BALL_RADIUS * 1.25f;
            const  float  chv_gap = BALL_RADIUS * 1.5f;
            float chv_elapsed = (static_cast<unsigned long>(nowMs) - chv_t0) / 1000.0f;
            float chv_offset = std::fmod(chv_elapsed * 40.0f, chv_spacing);

            gx::SolidBrush* chv_brush = nullptr;
            if (gx::Succeeded(pRT->CreateSolidColorBrush(
                gx::ColorF(1.0f, 1.0f, 1.0f, 0.25f), &chv_brush))) //yellow:(1.0f, 0.95f, 0.35f, 0.9f) -> white: (1.0f, 1.0f, 1.0f, 0.3f)
            {
                gx::PathGeometry* chv_geo = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&chv_geo)))
                {
                    gx::GeometrySink* chv_sink = nullptr;
                    if (gx::Succeeded(chv_geo->Open(&chv_sink)))
                    {
                        for (float d = chv_gap + chv_offset;
                            d < chv_maxD - chv_sweep;
                            d += chv_spacing)
                        {
                            gfx::Vec2 tip = {
                                chv_start.x + chv_dirX * d,
                                chv_start.y + chv_dirY * d };
                            float bkX = tip.x - chv_dirX * chv_sweep;
                            float bkY = tip.y - chv_dirY * chv_sweep;
                            // Perpendicular: rotate dir 90 degrees
                            float pX = -chv_dirY, pY = chv_dirX;
                            gfx::Vec2 lw = { bkX + pX * chv_halfW,
                                                 bkY + pY * chv_halfW };
                            gfx::Vec2 rw = { bkX - pX * chv_halfW,
                                                 bkY - pY * chv_halfW };
                            chv_sink->BeginFigure(lw, gx::FIGURE_BEGIN_HOLLOW);
                            chv_sink->AddLine(tip);
                            chv_sink->AddLine(rw);
                            chv_sink->EndFigure(gx::FIGURE_END_OPEN);
                        }
                        chv_sink->Close();
                        float chv_thickness = 8.0f; // [+] 2X thicker (Original was 4.0f)
                        pRT->DrawGeometry(chv_geo, chv_brush, chv_thickness);
                        //pRT->DrawGeometry(chv_geo, chv_brush, 4.0f);
                        chv_sink->Release();
                    }
                    chv_geo->Release();
                }
                chv_brush->Release();
            }
        } // end if (chv_ball)
    }

    /*chv_thickness: This is the value to change.A higher number increases the boldness of the chevrons.

    chv_halfW : Since the lines are now much thicker, you might find that the chevrons look "clunky." You can increase chv_halfW(currently BALL_RADIUS * 1.25f) to make the chevrons wider to match their new thickness.

    chv_sweep : This controls how "deep" the V - shape is.If you want a sharper or flatter arrow, adjust this value.*/

    /*
++=====================++
++=====================++ Orig Gemini AI /app
            static unsigned long  chv_t0 = static_cast<unsigned long>(nowMs);
            const  float  chv_spacing = 32.0f;
            const  float  chv_sweep = 12.0f;
            const  float  chv_halfW = BALL_RADIUS * 1.25f;
            const  float  chv_gap = BALL_RADIUS * 1.5f;
            float chv_elapsed = (static_cast<unsigned long>(nowMs) - chv_t0) / 1000.0f;
            float chv_offset = std::fmod(chv_elapsed * 40.0f, chv_spacing);

            gx::SolidBrush* chv_brush = nullptr;
            if (gx::Succeeded(pRT->CreateSolidColorBrush(
                gx::ColorF(1.0f, 1.0f, 1.0f, 0.3f), &chv_brush))) //yellow:(1.0f, 0.95f, 0.35f, 0.9f) -> white: (1.0f, 1.0f, 1.0f, 0.3f)
            {
                gx::PathGeometry* chv_geo = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&chv_geo)))
                {
                    gx::GeometrySink* chv_sink = nullptr;
                    if (gx::Succeeded(chv_geo->Open(&chv_sink)))
                    {
                        for (float d = chv_gap + chv_offset;
                            d < chv_maxD - chv_sweep;
                            d += chv_spacing)
                        {
                            gfx::Vec2 tip = {
                                chv_start.x + chv_dirX * d,
                                chv_start.y + chv_dirY * d };
                            float bkX = tip.x - chv_dirX * chv_sweep;
                            float bkY = tip.y - chv_dirY * chv_sweep;
                            // Perpendicular: rotate dir 90 degrees
                            float pX = -chv_dirY, pY = chv_dirX;
                            gfx::Vec2 lw = { bkX + pX * chv_halfW,
                                                 bkY + pY * chv_halfW };
                            gfx::Vec2 rw = { bkX - pX * chv_halfW,
                                                 bkY - pY * chv_halfW };
                            chv_sink->BeginFigure(lw, gx::FIGURE_BEGIN_HOLLOW);
                            chv_sink->AddLine(tip);
                            chv_sink->AddLine(rw);
                            chv_sink->EndFigure(gx::FIGURE_END_OPEN);
                        }
                        chv_sink->Close();
                        float chv_thickness = 8.0f; // [+] 2X thicker (Original was 4.0f)
                        pRT->DrawGeometry(chv_geo, chv_brush, chv_thickness);
                        //pRT->DrawGeometry(chv_geo, chv_brush, 4.0f);
                        chv_sink->Release();
                    }
                    chv_geo->Release();
                }
                chv_brush->Release();
            }
        } // end if (chv_ball)
    }
++=====================++
++=====================++

++=====================++
++=====================++ AI Studio Rounded
            static unsigned long chv_t0 = static_cast<unsigned long>(nowMs);
            const float chv_spacing = 32.0f;
            const float chv_sweep = 12.0f;
            const float chv_halfW = BALL_RADIUS * 1.6f; // Widened slightly to fit the thicker strokes (def: 1.25f)
            const float chv_gap = BALL_RADIUS * 1.5f;
            float chv_elapsed = (static_cast<unsigned long>(nowMs) - chv_t0) / 1000.0f;
            float chv_offset = std::fmod(chv_elapsed * 40.0f, chv_spacing);

            gx::SolidBrush* chv_brush = nullptr;
            if (gx::Succeeded(pRT->CreateSolidColorBrush(gx::ColorF(1.0f, 1.0f, 1.0f, 0.25f), &chv_brush))) //white: (1.0f, 1.0f, 1.0f, 0.75f) -> 0.85falpha | yellow: (1.0f, 0.95f, 0.35f, 0.75f) -> 0.5falpha -> 0.3falpha
            {
                gx::PathGeometry* chv_geo = nullptr;
                if (gx::Succeeded(pFactory->CreatePathGeometry(&chv_geo)))
                {
                    gx::GeometrySink* chv_sink = nullptr;
                    if (gx::Succeeded(chv_geo->Open(&chv_sink)))
                    {
                        for (float d = chv_gap + chv_offset; d < chv_maxD - chv_sweep; d += chv_spacing) {
                            gfx::Vec2 tip = { chv_start.x + chv_dirX * d, chv_start.y + chv_dirY * d };
                            float bkX = tip.x - chv_dirX * chv_sweep;
                            float bkY = tip.y - chv_dirY * chv_sweep;
                            float pX = -chv_dirY, pY = chv_dirX;
                            gfx::Vec2 lw = { bkX + pX * chv_halfW, bkY + pY * chv_halfW };
                            gfx::Vec2 rw = { bkX - pX * chv_halfW, bkY - pY * chv_halfW };
                            chv_sink->BeginFigure(lw, gx::FIGURE_BEGIN_HOLLOW);
                            chv_sink->AddLine(tip);
                            chv_sink->AddLine(rw);
                            chv_sink->EndFigure(gx::FIGURE_END_OPEN);
                        }
                        chv_sink->Close();

                        gx::StrokeStyleProperties cv_ssp;
                        memset(&cv_ssp, 0, sizeof(cv_ssp));
                        cv_ssp.startCap = gx::CAP_STYLE_ROUND;
                        cv_ssp.endCap = gx::CAP_STYLE_ROUND;
                        cv_ssp.dashCap = gx::CAP_STYLE_ROUND;
                        cv_ssp.lineJoin = gx::LINE_JOIN_ROUND;
                        cv_ssp.miterLimit = 1.0f;
                        cv_ssp.dashStyle = gx::DASH_STYLE_SOLID;

                        // ---> [ADJUST THIS VALUE TO CHANGE THICKNESS] <---
                        // Increased from 4.0f to 10.0f for massive visibility
                        float chevronThickness = 10.0f;

                        gx::StrokeStyleObj* cv_ss = nullptr;
                        if (gx::Succeeded(pFactory->CreateStrokeStyle(&cv_ssp, nullptr, 0, &cv_ss))) {
                            pRT->DrawGeometry(chv_geo, chv_brush, chevronThickness, cv_ss);
                            cv_ss->Release();
                        }
                        else {
                            pRT->DrawGeometry(chv_geo, chv_brush, chevronThickness);
                        }
                        chv_sink->Release();
                    }
                    chv_geo->Release();
                }
                chv_brush->Release();
            }
        }
    }
++=====================++
++=====================++
    */
    // =========================================================================
    // END 3RD AIMING-AID
    // =========================================================================

    gx::SafeRelease(&pBrush);
    gx::SafeRelease(&pGhostBrush);
    gx::SafeRelease(&pCueBrush);
    gx::SafeRelease(&pReflectBrush);
    gx::SafeRelease(&pCyanBrush);
    gx::SafeRelease(&pPurpleBrush);
    gx::SafeRelease(&pDashedStyle);
}

} // namespace render
