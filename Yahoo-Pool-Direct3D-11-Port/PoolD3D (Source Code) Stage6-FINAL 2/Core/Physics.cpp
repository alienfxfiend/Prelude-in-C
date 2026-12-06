#include "Physics.h"
#include "Geometry2D.h"
#include <algorithm>
#include <cmath>

namespace pool {

// =============================================================================
//  UpdatePhysics - one frame of motion
// =============================================================================
void Physics::UpdatePhysics() {
    auto& balls = m_m.balls;
    for (size_t i = 0; i < balls.size(); ++i) {
        Ball& b = balls[i];
        if (b.isPocketed) continue;

        // --- Update rotation based on velocity (visual) ---
        float speed = sqrtf(b.vx * b.vx + b.vy * b.vy);
        if (speed > 0.01f) {
            b.rotationAngle += b.vx / (BALL_RADIUS * 10.0f);
            const float TWO_PI = 2.0f * 3.1415926535f;
            if (b.rotationAngle > TWO_PI) b.rotationAngle -= TWO_PI;
            if (b.rotationAngle < 0) b.rotationAngle += TWO_PI;
        }

        // move
        b.x += b.vx;
        b.y += b.vy;

        // Apply friction
        b.vx *= FRICTION;
        b.vy *= FRICTION;

        // --- ROTATION UPDATE: convert linear motion into visual rotation ---
        {
            const float eps = 1e-5f;
            float vx = b.vx, vy = b.vy;
            float spd = sqrtf(vx * vx + vy * vy);
            if (spd > eps) {
                float distance = spd;
                float deltaAngle = distance / BALL_RADIUS;
                float sign = (vx > 0.0f) ? 1.0f : -1.0f;
                if (fabsf(vx) < 0.0001f) sign = (vy > 0.0f) ? 1.0f : -1.0f;
                b.rotationAngle += deltaAngle * sign;
                if (b.rotationAngle > 2.0f * PI) b.rotationAngle = fmodf(b.rotationAngle, 2.0f * PI);
                if (b.rotationAngle < -2.0f * PI) b.rotationAngle = fmodf(b.rotationAngle, 2.0f * PI);
                b.rotationAxis = atan2f(vy, vx) + (PI * 0.5f);
            }
        }

        // Record ball path for high-precision rendering
        if (m_m.currentGameState == SHOT_IN_PROGRESS && !b.isPocketed) {
            std::vector<gfx::Vec2>& trail = m_m.g_tempShotTrails[b.id];
            // record if empty OR moved > 1.4 px (captures micro-turns and wall bounces)
            if (trail.empty() || GetDistanceSq(trail.back().x, trail.back().y, b.x, b.y) > 2.0f)
                trail.push_back(gfx::Vec2(b.x, b.y));
        }

        // Stop balls if velocity is very low
        if (GetDistanceSq(b.vx, b.vy, 0, 0) < MIN_VELOCITY_SQ) { b.vx = 0; b.vy = 0; }

        // Final clamp: a ball may never escape the table, even if the wall test was skipped near a pocket mouth.
        const float leftBound = TABLE_LEFT + BALL_RADIUS;
        const float rightBound = TABLE_RIGHT - BALL_RADIUS;
        const float topBound = TABLE_TOP + BALL_RADIUS;
        const float bottomBound = TABLE_BOTTOM - BALL_RADIUS;
        if (b.x < leftBound)   { b.x = leftBound;   b.vx = fabsf(b.vx); }
        if (b.x > rightBound)  { b.x = rightBound;  b.vx = -fabsf(b.vx); }
        if (b.y < topBound)    { b.y = topBound;    b.vy = fabsf(b.vy); }
        if (b.y > bottomBound) { b.y = bottomBound; b.vy = -fabsf(b.vy); }
    }
}

// =============================================================================
//  CheckCollisions - rim segments, cushions, ball/ball
// =============================================================================
void Physics::CheckCollisions() {
    auto& balls = m_m.balls;
    int& firstHitBallIdThisShot = m_m.firstHitBallIdThisShot;
    float& firstHitTimeThisShot = m_m.firstHitTimeThisShot;
    bool& cueHitObjectBallThisShot = m_m.cueHitObjectBallThisShot;
    bool& railHitAfterContact = m_m.railHitAfterContact;
    float& cueSpinX = m_m.cueSpinX;
    float& cueSpinY = m_m.cueSpinY;

    // Lock first-hit recording to the FIRST physics frame in which the cue ball collides with an object
    // ball: the per-frame impact time is only comparable within the SAME frame.
    bool firstHitLockedFromPreviousFrame = (firstHitBallIdThisShot != -1);
    firstHitTimeThisShot = -1.0f;                          // reset per-frame intra-frame tracker

    float left = TABLE_LEFT, right = TABLE_RIGHT, top = TABLE_TOP, bottom = TABLE_BOTTOM;

    bool playedWallSoundThisFrame = false;
    bool playedCollideSoundThisFrame = false;
    for (size_t i = 0; i < balls.size(); ++i) {
        Ball& b1 = balls[i];
        if (b1.isPocketed) continue;

        // Pocket detection has priority over every other collision: if the ball is inside a pocket's
        // hittable area, skip all wall/rim physics for it (CheckPockets sinks it).
        bool skipAllWallCollisions = false;
        for (int p = 0; p < 6; ++p) {
            if (m_t.IsBallTouchingPocketMask(b1, p)) { skipAllWallCollisions = true; break; }
        }
        if (skipAllWallCollisions) continue;

        // --- Accurate V-cut rim collision physics (12 segments) ---
        for (int j = 0; j < 12; ++j) {
            const gfx::Vec2 p1 = m_t.RimSegments()[j][0];
            const gfx::Vec2 p2 = m_t.RimSegments()[j][1];
            float distSq = PointToLineSegmentDistanceSq(gfx::Vec2(b1.x, b1.y), p1, p2);

            if (distSq < BALL_RADIUS * BALL_RADIUS) {
                float segDx = p2.x - p1.x, segDy = p2.y - p1.y;
                float normalX = -segDy, normalY = segDx;
                float normalLen = sqrtf(normalX * normalX + normalY * normalY);
                if (normalLen > 1e-6f) { normalX /= normalLen; normalY /= normalLen; }

                float dot = b1.vx * normalX + b1.vy * normalY;
                b1.vx -= 2 * dot * normalX;
                b1.vy -= 2 * dot * normalY;

                b1.x += normalX * (BALL_RADIUS - sqrtf(distSq));
                b1.y += normalY * (BALL_RADIUS - sqrtf(distSq));
                if (!playedWallSoundThisFrame) {
                    if (m_ev) m_ev->OnWallHit();
                    playedWallSoundThisFrame = true;
                }
                break;                                      // a ball can only hit one wall segment per frame
            }
        }

        // --- outer cushions, but not where a pocket opens ---
        bool nearPocket[6];
        for (int p = 0; p < 6; ++p) {
            float physicalPocketRadius = ((p == 1 || p == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS) * 1.05f;
            float checkRadiusSq = (physicalPocketRadius + BALL_RADIUS) * (physicalPocketRadius + BALL_RADIUS) * 1.1f;
            nearPocket[p] = GetDistanceSq(b1.x, b1.y, pocketPositions[p].x, pocketPositions[p].y) < checkRadiusSq;
        }
        bool nearTopLeftPocket = nearPocket[0];
        bool nearTopMidPocket = nearPocket[1];
        bool nearTopRightPocket = nearPocket[2];
        bool nearBottomLeftPocket = nearPocket[3];
        bool nearBottomMidPocket = nearPocket[4];
        bool nearBottomRightPocket = nearPocket[5];

        bool collidedWallThisBall = false;
        if (b1.x - BALL_RADIUS < left) {
            if (!nearTopLeftPocket && !nearBottomLeftPocket) {
                b1.x = left + BALL_RADIUS; b1.vx *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) { if (m_ev) m_ev->OnWallHit(); playedWallSoundThisFrame = true; }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.x + BALL_RADIUS > right) {
            if (!nearTopRightPocket && !nearBottomRightPocket) {
                b1.x = right - BALL_RADIUS; b1.vx *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) { if (m_ev) m_ev->OnWallHit(); playedWallSoundThisFrame = true; }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.y - BALL_RADIUS < top) {
            if (!nearTopLeftPocket && !nearTopMidPocket && !nearTopRightPocket) {
                b1.y = top + BALL_RADIUS; b1.vy *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) { if (m_ev) m_ev->OnWallHit(); playedWallSoundThisFrame = true; }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.y + BALL_RADIUS > bottom) {
            if (!nearBottomLeftPocket && !nearBottomMidPocket && !nearBottomRightPocket) {
                b1.y = bottom - BALL_RADIUS; b1.vy *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) { if (m_ev) m_ev->OnWallHit(); playedWallSoundThisFrame = true; }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (collidedWallThisBall) {
            if (b1.x <= left + BALL_RADIUS || b1.x >= right - BALL_RADIUS) { b1.vy += cueSpinX * b1.vx * 0.05f; }
            if (b1.y <= top + BALL_RADIUS || b1.y >= bottom - BALL_RADIUS) { b1.vx -= cueSpinY * b1.vy * 0.05f; }
            cueSpinX *= 0.7f; cueSpinY *= 0.7f;
        }

        // --- ball / ball with continuous-collision correction ---
        for (size_t j = i + 1; j < balls.size(); ++j) {
            Ball& b2 = balls[j];
            if (b2.isPocketed) continue;

            float dx = b2.x - b1.x, dy = b2.y - b1.y;
            float distSq = dx * dx + dy * dy;
            float minDist = BALL_RADIUS * 2.0f;

            if (distSq > 1e-6 && distSq < minDist * minDist) {
                float dist = sqrtf(distSq);
                float rvx = b1.vx - b2.vx;
                float rvy = b1.vy - b2.vy;

                // Frame-start relative position: skip pairs that were already overlapping and separating.
                float true_rvx = rvx / FRICTION;
                float true_rvy = rvy / FRICTION;
                float start_dx = dx + true_rvx;
                float start_dy = dy + true_rvy;
                float B_true = dx * true_rvx + dy * true_rvy;
                if (B_true <= 0.0f && (start_dx * start_dx + start_dy * start_dy < minDist * minDist)) continue;

                float rvSq = true_rvx * true_rvx + true_rvy * true_rvy;
                float nx, ny;
                float currentImpactTime = 0.0f;
                if (rvSq > 1e-6f) {
                    float A = rvSq;
                    float C = distSq - minDist * minDist;               // negative: they overlap
                    float discriminant = B_true * B_true - A * C;
                    if (discriminant > 0.0f) {
                        float t = (-B_true + sqrtf(discriminant)) / A;  // time back to the exact impact
                        currentImpactTime = t;
                        float exactDx = dx + true_rvx * t;
                        float exactDy = dy + true_rvy * t;
                        float exactDist = sqrtf(exactDx * exactDx + exactDy * exactDy);
                        if (exactDist > 1e-6f) { nx = exactDx / exactDist; ny = exactDy / exactDist; }
                        else { nx = dx / dist; ny = dy / dist; }
                    } else { nx = dx / dist; ny = dy / dist; }
                } else { nx = dx / dist; ny = dy / dist; }

                float overlap = minDist - dist;
                b1.x -= overlap * 0.5f * nx; b1.y -= overlap * 0.5f * ny;
                b2.x += overlap * 0.5f * nx; b2.y += overlap * 0.5f * ny;

                float velAlongNormal = rvx * nx + rvy * ny;
                if (velAlongNormal > 0) {
                    if (!playedCollideSoundThisFrame) {
                        if (m_ev) m_ev->OnBallHit();
                        playedCollideSoundThisFrame = true;
                    }
                    if (b1.id == 0 || b2.id == 0) {
                        cueHitObjectBallThisShot = true;
                        if (!firstHitLockedFromPreviousFrame && currentImpactTime > firstHitTimeThisShot) {
                            firstHitBallIdThisShot = (b1.id == 0) ? b2.id : b1.id;
                            firstHitTimeThisShot = currentImpactTime;
                        }
                    }
                    float impulse = velAlongNormal;
                    b1.vx -= impulse * nx; b1.vy -= impulse * ny;
                    b2.vx += impulse * nx; b2.vy += impulse * ny;

                    if (b1.id == 0 || b2.id == 0) {                     // spin effect on cue/object contact
                        float spinEffectFactor = 0.08f;
                        b1.vx += (cueSpinY * ny - cueSpinX * nx) * spinEffectFactor;
                        b1.vy += (cueSpinY * nx + cueSpinX * ny) * spinEffectFactor;
                        b2.vx -= (cueSpinY * ny - cueSpinX * nx) * spinEffectFactor;
                        b2.vy -= (cueSpinY * nx + cueSpinX * ny) * spinEffectFactor;
                        cueSpinX *= 0.85f; cueSpinY *= 0.85f;
                    }
                }
            }
        }
    }
}

// =============================================================================
//  CheckPockets
// =============================================================================
bool Physics::CheckPockets() {
    bool anyPocketed = false;
    bool playedPocketSound = false;                         // sound at most once per call
    for (auto& b : m_m.balls) {
        if (b.isPocketed) continue;
        for (int p = 0; p < 6; ++p) {
            if (m_t.IsBallTouchingPocketMask(b, p)) {
                bool playerWasOn8 = m_m.IsPlayerOnEightBall(m_m.currentPlayer);
                m_m.g_pocketHistory.push_back({ b.id, m_m.currentPlayer, playerWasOn8 });
                b.isPocketed = true;
                b.vx = b.vy = 0.0f;
                m_m.pocketedThisTurn.push_back(b.id);
                anyPocketed = true;
                if (b.id == 8) m_m.lastEightBallPocketIndex = p;
                if (!playedPocketSound) {
                    if (m_ev) m_ev->OnPocketed();
                    playedPocketSound = true;
                }
                break;                                      // pocketed: no need to check other pockets
            }
        }
    }
    return anyPocketed;
}

// =============================================================================
//  ApplyShot
// =============================================================================
void Physics::ApplyShot(float power, float angle, float spinX, float spinY) {
    Ball* cueBall = m_m.GetCueBall();
    if (!cueBall) return;

    // Network layer sends the shot BEFORE it is applied locally so both sides shoot simultaneously.
    if (m_ev) m_ev->OnBeforeShot(angle, power, spinX, spinY);

    // Undo: only save when a human shoots; a CPU shot invalidates the previous undo (prevents exploits).
    if (!m_m.isPlayer2AI || m_m.currentPlayer == 1) m_m.SaveStateForUndo();
    else m_m.g_hasUndo = false;

    // Start recording paths for this shot
    m_m.g_lastShotTrails.clear();
    m_m.g_tempShotTrails.clear();
    for (const auto& ball : m_m.balls)
        if (!ball.isPocketed) m_m.g_tempShotTrails[ball.id].push_back(gfx::Vec2(ball.x, ball.y));

    if (power > 0.1f && m_ev) m_ev->OnCueStrike();

    // 1. Initial forward trajectory
    cueBall->vx = cosf(angle) * power;
    cueBall->vy = sinf(angle) * power;
    // 2. English: top/draw (spinY) alters forward momentum slightly...
    cueBall->vx += cosf(angle) * spinY * 0.5f;
    cueBall->vy += sinf(angle) * spinY * 0.5f;
    //    ...left/right (spinX) causes "squirt" (perpendicular deflection)
    cueBall->vx += sinf(angle) * spinX * 0.5f;
    cueBall->vy -= cosf(angle) * spinX * 0.5f;

    // Clear hints on shot execution
    m_m.g_hintActive = false;
    if (m_ev) m_ev->OnHintsInvalidated();

    m_m.cueSpinX = spinX;
    m_m.cueSpinY = spinY;

    // Reset foul tracking for the new shot
    m_m.firstHitBallIdThisShot = -1;
    m_m.firstHitTimeThisShot = -1.0f;
    m_m.cueHitObjectBallThisShot = false;
    m_m.railHitAfterContact = false;

    if (m_m.isOpeningBreakShot) m_m.isOpeningBreakShot = false;   // opening break taken
}

} // namespace pool
