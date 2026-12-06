// ==============================================================================
//  OriginalPhysicsReference.inc
//  VERBATIM copy of your V76 PointToLineSegmentDistanceSq, UpdatePhysics, CheckCollisions and
//  CheckPockets (including their commented-out code). Used ONLY by Tests/PhysicsTests.cpp, which
//  runs the same shots through this original code and through the new pool::Physics class and
//  requires identical results. Not part of the game build.
//  The ONLY edit: `std::thread(` -> `FakeThread(` (a synchronous stub, so sound calls can be counted).
// ==============================================================================
float PointToLineSegmentDistanceSq(D2D1_POINT_2F p, D2D1_POINT_2F a, D2D1_POINT_2F b) {
    float l2 = GetDistanceSq(a.x, a.y, b.x, b.y);
    if (l2 == 0.0f) return GetDistanceSq(p.x, p.y, a.x, a.y); // Segment is a point
    // Consider P projecting onto the line AB infinite line
    // t = [(P-A) . (B-A)] / |B-A|^2
    float t = ((p.x - a.x) * (b.x - a.x) + (p.y - a.y) * (b.y - a.y)) / l2;
    t = std::max(0.0f, std::min(1.0f, t)); // Clamp t to the segment [0, 1]
    // Projection falls on the segment
    D2D1_POINT_2F projection = D2D1::Point2F(a.x + t * (b.x - a.x), a.y + t * (b.y - a.y));
    return GetDistanceSq(p.x, p.y, projection.x, projection.y);
}
// --- End New Helper ---
void UpdatePhysics() {
    for (size_t i = 0; i < balls.size(); ++i) {
        Ball& b = balls[i];
        if (!b.isPocketed) {

            // --- FOOLPROOF FIX: Update rotation based on velocity ---
            float speed = sqrtf(b.vx * b.vx + b.vy * b.vy);
            if (speed > 0.01f) {
                // The amount of rotation is proportional to the distance traveled.
                // We can use the horizontal velocity component for a simple, effective rolling look.
                b.rotationAngle += b.vx / (BALL_RADIUS * 10.0f); // Adjust divisor for spin speed

                // Normalize the angle to keep it within the 0 to 2*PI range
                const float TWO_PI = 2.0f * 3.1415926535f;
                if (b.rotationAngle > TWO_PI) b.rotationAngle -= TWO_PI;
                if (b.rotationAngle < 0) b.rotationAngle += TWO_PI;
            }
            // --- End Rotation Fix ---

                        // move
            b.x += b.vx;
            b.y += b.vy;

            // --- Update rotation from distance travelled this frame ---
            // Use the magnitude of the displacement (speed) to compute angular change:
            //   deltaAngle (radians) = distance / radius
            // This produces physically-plausible rotation regardless of direction.
            /* {
                float speed = sqrtf(b.vx * b.vx + b.vy * b.vy); // distance units per frame
                if (speed > 1e-6f) {
                    float deltaAngle = speed / BALL_RADIUS; // radians
                    // subtract -> clockwise feel, you can invert if you prefer
                    b.rotationAngle -= deltaAngle;
                    // keep angle bounded to avoid large drift (optional)
                    if (b.rotationAngle > 2.0f * PI || b.rotationAngle < -2.0f * PI)
                        b.rotationAngle = fmodf(b.rotationAngle, 2.0f * PI);
                }
            }*/

            // Apply friction
            b.vx *= FRICTION;
            b.vy *= FRICTION;

            // --- ROTATION UPDATE: convert linear motion into visual rotation ---
            // Use the distance moved per frame (approx = speed since position increased by vx/vy per tick)
            // and convert to angular delta: deltaAngle = distance / radius.
            // Choose a sign so opposite directions produce opposite rotation.
            {
                const float eps = 1e-5f;
                float vx = b.vx;
                float vy = b.vy;
                float speed = sqrtf(vx * vx + vy * vy);
                if (speed > eps) {
                    // distance moved this frame (we assume velocity units per tick)
                    float distance = speed; // velocities are per-tick; scale if you have explicit dt
                    float deltaAngle = distance / BALL_RADIUS; // radians per tick

                    // Heuristic sign: prefer rightwards motion to rotate positive, leftwards negative.
                    // This is a simple robust sign determination that gives visually plausible spin.
                    float sign = (vx > 0.0f) ? 1.0f : -1.0f;

                    // A small refinement: if horizontal velocity near zero, base sign on vertical
                    if (fabsf(vx) < 0.0001f) sign = (vy > 0.0f) ? 1.0f : -1.0f;

                    b.rotationAngle += deltaAngle * sign;

                    // Keep angle bounded to avoid large values
                    if (b.rotationAngle > 2.0f * PI) b.rotationAngle = fmodf(b.rotationAngle, 2.0f * PI);
                    if (b.rotationAngle < -2.0f * PI) b.rotationAngle = fmodf(b.rotationAngle, 2.0f * PI);

                    // rotation axis = direction perpendicular to travel. Used for highlight offset.
                    b.rotationAxis = atan2f(vy, vx) + (PI * 0.5f);
                }
            }
            // --- End rotation update ---

                   // [+] NEW: Record ball path for high-precision rendering
            if (currentGameState == SHOT_IN_PROGRESS && !b.isPocketed) {
                std::vector<D2D1_POINT_2F>& trail = g_tempShotTrails[b.id];
                // Record if trail is empty OR ball moved > 1.4 pixels (sqrt(2))
                // This captures micro-turns and wall bounces accurately.
                if (trail.empty() || GetDistanceSq(trail.back().x, trail.back().y, b.x, b.y) > 2.0f) {
                    trail.push_back(D2D1::Point2F(b.x, b.y));
                }
            }

            // Stop balls if velocity is very low
            if (GetDistanceSq(b.vx, b.vy, 0, 0) < MIN_VELOCITY_SQ) {
                b.vx = 0;
                b.vy = 0;
            }

            /* -----------------------------------------------------------------
   Additional clamp to guarantee the ball never escapes the table.
   The existing wall–collision code can momentarily disable the
   reflection test while the ball is close to a pocket mouth;
   that rare case allowed it to ‘slide’ through the cushion and
   leave the board.  We therefore enforce a final boundary check
   after the normal physics step.
   ----------------------------------------------------------------- */
            const float leftBound = TABLE_LEFT + BALL_RADIUS;
            const float rightBound = TABLE_RIGHT - BALL_RADIUS;
            const float topBound = TABLE_TOP + BALL_RADIUS;
            const float bottomBound = TABLE_BOTTOM - BALL_RADIUS;

            if (b.x < leftBound) { b.x = leftBound;   b.vx = fabsf(b.vx); }
            if (b.x > rightBound) { b.x = rightBound;  b.vx = -fabsf(b.vx); }
            if (b.y < topBound) { b.y = topBound;    b.vy = fabsf(b.vy); }
            if (b.y > bottomBound) { b.y = bottomBound; b.vy = -fabsf(b.vy); }
        }
    }
}
void CheckCollisions() {
    // ── BUG FIX: Lock the first-hit recording to the FIRST physics frame in
    //    which the cue ball collides with an object ball. The per-frame CCD
    //    `t` value (currentImpactTime) is ONLY valid for ranking collisions
    //    within the SAME frame.  Comparing it across different frames allowed
    //    later-frame collisions to overwrite the true first-hit ball, causing
    //    false "wrong ball first" foul calls — the primary cause of the
    //    CPU's snowballing foul bug in 8-Ball mode.
    bool firstHitLockedFromPreviousFrame = (firstHitBallIdThisShot != -1);
    firstHitTimeThisShot = -1.0f;  // reset per-frame intra-frame tracker

    float left = TABLE_LEFT;
    float right = TABLE_RIGHT;
    float top = TABLE_TOP;
    float bottom = TABLE_BOTTOM;

    bool playedWallSoundThisFrame = false;
    bool playedCollideSoundThisFrame = false;
    for (size_t i = 0; i < balls.size(); ++i) {
        Ball& b1 = balls[i];
        if (b1.isPocketed) continue;

        // --- DEFINITIVE FIX: Prioritize Pocket Detection Over All Other Collisions ---
// As the advisory correctly states, we must check if a ball is in a pocket's area FIRST.
// If it is, we skip ALL other wall/rim physics for that ball on this frame to
// prevent it from incorrectly bouncing off the edge.
        bool skipAllWallCollisions = false;
        for (int p = 0; p < 6; ++p) {
            if (IsBallTouchingPocketMask_D2D(b1, p)) {
                skipAllWallCollisions = true;
                break; // Ball is in a pocket's hittable area, no need to check other pockets.
            }
        }

        // If the ball is in a pocket area, we jump straight to checking the next ball.
        // The CheckPockets() function, which runs in the main game loop, will handle the sinking.
        if (skipAllWallCollisions) {
            continue;
        }
        // --- END OF POCKET PRIORITY FIX ---

        // --- FOOLPROOF FIX 2: Synchronize Rim Collision with Pocketing ---
        // If a ball is already inside a pocket's mask area, we MUST skip rim collision
        // to prevent it from bouncing back out.
        bool skipRimCollisionForThisBall = false;
        /*for (int p = 0; p < 6; ++p) {
            if (IsBallTouchingPocketMask_D2D(b1, p)) {
                skipRimCollisionForThisBall = true;
                break;
            }
        }
        if (skipRimCollisionForThisBall) {
            continue; // Skip all wall/rim collision checks for this ball and move to the next.
        }*/
        // --- END OF SYNCHRONIZATION FIX ---

        // --- FOOLPROOF FIX 1: Accurate V-Cut Rim Collision Physics ---
//const float rimWidth = 15.0f;
        //const float vCutDepth = 35.0f; // How deep the V-cut is.

        // --- NEW: If this ball already overlaps a pocket mouth/area then skip rim collision.
        // Rationale: avoid reflecting balls back off the rim when they are inside the V-cut opening.
        //bool skipRimCollisionForThisBall = false;
        /*for (int p = 0; p < 6; ++p) {
            if (IsBallInPocketPolygon(b1, p) || IsBallTouchingPocketMask_D2D(b1, p)) {
                skipRimCollisionForThisBall = true;
                break;
            }
        }*/

        // If the ball is not near a pocket mouth, do the rim collision tests. Otherwise allow pocketing logic.
        if (!skipAllWallCollisions) { // We can reuse the flag from the definitive fix.
        //if (!skipRimCollisionForThisBall) {
            // Define the 12 vertices of the new inner rim boundary
            D2D1_POINT_2F vertices[12] = {
                /*0*/ D2D1::Point2F(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE),                                 // Top-Left pocket V-cut (inner point)
                /*1*/ D2D1::Point2F(TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS),                                 // Top-Left pocket V-cut (outer point)
                /*2*/ D2D1::Point2F(TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS),                                // Top-Right pocket V-cut (outer point)
                /*3*/ D2D1::Point2F(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE),                                 // Top-Right pocket V-cut (inner point)
                /*4*/ D2D1::Point2F(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE),                              // Bottom-Right pocket V-cut (inner point)
                /*5*/ D2D1::Point2F(TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS),                              // Bottom-Right pocket V-cut (outer point)
                /*6*/ D2D1::Point2F(TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS),                               // Bottom-Left pocket V-cut (outer point)
                /*7*/ D2D1::Point2F(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE),                               // Bottom-Left pocket V-cut (inner point)
                /*8*/ D2D1::Point2F(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2),           // Mid-Left pocket V-cut (top point)
                /*9*/ D2D1::Point2F(TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2),           // Mid-Left pocket V-cut (bottom point)
                /*10*/ D2D1::Point2F(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2),          // Mid-Right pocket V-cut (bottom point)
                /*11*/ D2D1::Point2F(TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2)           // Mid-Right pocket V-cut (top point)
            };

            // Define the 12 line segments that form the entire inner boundary
            D2D1_POINT_2F segments[12][2] = {
                { vertices[1], vertices[2] },   // Top rail
                { vertices[2], vertices[3] },   // Top-Right V
                { vertices[3], vertices[11] },  // Right rail (top part)
                { vertices[11], vertices[10] }, // Right rail (middle part - straight)
                { vertices[10], vertices[4] },  // Right rail (bottom part)
                { vertices[4], vertices[5] },   // Bottom-Right V
                { vertices[5], vertices[6] },   // Bottom rail
                { vertices[6], vertices[7] },   // Bottom-Left V
                { vertices[7], vertices[9] },   // Left rail (bottom part)
                { vertices[9], vertices[8] },   // Left rail (middle part - straight)
                { vertices[8], vertices[0] },   // Left rail (top part)
                { vertices[0], vertices[1] }    // Top-Left V
            };

            for (int j = 0; j < 12; ++j) { // Iterate through all 12 rim segments
                D2D1_POINT_2F p1 = segments[j][0];
                D2D1_POINT_2F p2 = segments[j][1];
                float distSq = PointToLineSegmentDistanceSq(D2D1::Point2F(b1.x, b1.y), p1, p2);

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
                        if (!g_soundEffectsMuted) {
                            PlayGameSound(IDR_WAV_WALL);
                            //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                        }
                        //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                        playedWallSoundThisFrame = true;
                    }
                    break; // A ball can only hit one wall segment per frame.
                }
            }
        }
        // --- END OF V-CUT RIM COLLISION FIX ---

        /*// --- FOOLPROOF FIX 1: Inner Chamfered Rim Collision ---
        const float rimWidth = 15.0f; // This MUST match the rimWidth in DrawTable
        const float rimLeft = TABLE_LEFT + rimWidth;
        const float rimRight = TABLE_RIGHT - rimWidth;
        const float rimTop = TABLE_TOP + rimWidth;
        const float rimBottom = TABLE_BOTTOM - rimWidth;

        // Check for collision with the four segments of the inner rim
        if (b1.x - BALL_RADIUS < rimLeft && b1.x > TABLE_LEFT) {
            b1.x = rimLeft + BALL_RADIUS;
            b1.vx *= -1.0f; // Reverse horizontal velocity
            if (!playedWallSoundThisFrame) {
                FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                playedWallSoundThisFrame = true;
            }
        }
        if (b1.x + BALL_RADIUS > rimRight && b1.x < TABLE_RIGHT) {
            b1.x = rimRight - BALL_RADIUS;
            b1.vx *= -1.0f;
            if (!playedWallSoundThisFrame) {
                FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                playedWallSoundThisFrame = true;
            }
        }
        if (b1.y - BALL_RADIUS < rimTop && b1.y > TABLE_TOP) {
            b1.y = rimTop + BALL_RADIUS;
            b1.vy *= -1.0f; // Reverse vertical velocity
            if (!playedWallSoundThisFrame) {
                FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                playedWallSoundThisFrame = true;
            }
        }
        if (b1.y + BALL_RADIUS > rimBottom && b1.y < TABLE_BOTTOM) {
            b1.y = rimBottom - BALL_RADIUS;
            b1.vy *= -1.0f;
            if (!playedWallSoundThisFrame) {
                FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                playedWallSoundThisFrame = true;
            }
        }
        // --- END OF RIM COLLISION FIX ---*/

        bool nearPocket[6];
        for (int p = 0; p < 6; ++p) {
            // Use correct radius to check if a ball is near a pocket to prevent wall collisions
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
                if (!playedWallSoundThisFrame) {
                    if (!g_soundEffectsMuted) {
                        FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                    }
                    playedWallSoundThisFrame = true;
                }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.x + BALL_RADIUS > right) {
            if (!nearTopRightPocket && !nearBottomRightPocket) {
                b1.x = right - BALL_RADIUS; b1.vx *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) {
                    if (!g_soundEffectsMuted) {
                        FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                    }
                    playedWallSoundThisFrame = true;
                }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.y - BALL_RADIUS < top) {
            if (!nearTopLeftPocket && !nearTopMidPocket && !nearTopRightPocket) {
                b1.y = top + BALL_RADIUS; b1.vy *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) {
                    if (!g_soundEffectsMuted) {
                        FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                    }
                    playedWallSoundThisFrame = true;
                }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (b1.y + BALL_RADIUS > bottom) {
            if (!nearBottomLeftPocket && !nearBottomMidPocket && !nearBottomRightPocket) {
                b1.y = bottom - BALL_RADIUS; b1.vy *= -1.0f; collidedWallThisBall = true;
                if (!playedWallSoundThisFrame) {
                    if (!g_soundEffectsMuted) {
                        FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("wall.wav")).detach();
                    }
                    playedWallSoundThisFrame = true;
                }
                if (cueHitObjectBallThisShot) railHitAfterContact = true;
            }
        }
        if (collidedWallThisBall) {
            if (b1.x <= left + BALL_RADIUS || b1.x >= right - BALL_RADIUS) { b1.vy += cueSpinX * b1.vx * 0.05f; }
            if (b1.y <= top + BALL_RADIUS || b1.y >= bottom - BALL_RADIUS) { b1.vx -= cueSpinY * b1.vy * 0.05f; }
            cueSpinX *= 0.7f; cueSpinY *= 0.7f;
        }
        for (size_t j = i + 1; j < balls.size(); ++j) {
            Ball& b2 = balls[j];
            if (b2.isPocketed) continue;
            float dx = b2.x - b1.x; float dy = b2.y - b1.y;
            float distSq = dx * dx + dy * dy;
            float minDist = BALL_RADIUS * 2.0f;
            if (distSq > 1e-6 && distSq < minDist * minDist) {
                float dist = sqrtf(distSq);

                // --- BUG FIX: Exact Time-Of-Impact (CCD) Normal ---
// Replaces the basic discrete normal to prevent high-speed cut shots from misfiring
// or deviating from the AI/Chevron continuous geometry predictions.
                float rvx = b1.vx - b2.vx;
                float rvy = b1.vy - b2.vy;

                // [+] ULTIMATE PHYSICS FIX: Reverse the FRICTION multiplier to find the TRUE start position.
                // Because positions are updated BEFORE friction is applied, but collisions are checked AFTER,
                // we must divide by FRICTION to accurately reconstruct the exact path the ball took.
                // Without this, the engine underestimates the start distance of thin cut shots, 
                // falsely flags them as "sticky overlapping balls", and lets them phase through!
                float true_rvx = rvx / FRICTION;
                float true_rvy = rvy / FRICTION;
                float start_dx = dx + true_rvx;
                float start_dy = dy + true_rvy;
                float B_true = dx * true_rvx + dy * true_rvy;

                // Sticky Balls Fix: Ignore separating balls ONLY IF they were overlapping when the frame began.
                if (B_true <= 0.0f && (start_dx * start_dx + start_dy * start_dy < minDist * minDist)) {
                    continue;
                }

                float rvSq = true_rvx * true_rvx + true_rvy * true_rvy;
                float nx, ny;
                float currentImpactTime = 0.0f; // [+] ADD THIS

                if (rvSq > 1e-6f) {
                    float A = rvSq;
                    float C = distSq - minDist * minDist; // Negative because they overlap
                    float discriminant = B_true * B_true - A * C;

                    if (discriminant > 0.0f) {
                        float t = (-B_true + sqrtf(discriminant)) / A; // Time back to exact impact
                        currentImpactTime = t; // [+] RECORD THE TIME
                        float exactDx = dx + true_rvx * t;
                        float exactDy = dy + true_rvy * t;
                        float exactDist = sqrtf(exactDx * exactDx + exactDy * exactDy);
                        if (exactDist > 1e-6f) {
                            nx = exactDx / exactDist;
                            ny = exactDy / exactDist;
                        }
                        else {
                            nx = dx / dist; ny = dy / dist;
                        }
                    }
                    else {
                        nx = dx / dist; ny = dy / dist;
                    }
                }
                else {
                    nx = dx / dist; ny = dy / dist;
                }

                float overlap = minDist - dist;
                // Note: we separate them along the TRUE continuous normal for perfect physical accuracy
                b1.x -= overlap * 0.5f * nx; b1.y -= overlap * 0.5f * ny;
                b2.x += overlap * 0.5f * nx; b2.y += overlap * 0.5f * ny;
                // --- End of Exact Normal Fix ---

                // The collision response (impulse) uses the CURRENT friction-reduced velocities
                float velAlongNormal = rvx * nx + rvy * ny;
                if (velAlongNormal > 0) {
                    if (!playedCollideSoundThisFrame) {
                        if (!g_soundEffectsMuted) {
                            PlayGameSound(IDR_WAV_HIT);
                            //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("poolballhit.wav")).detach();
                        }
                        //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("poolballhit.wav")).detach();
                        playedCollideSoundThisFrame = true;
                    }
                    if (b1.id == 0 || b2.id == 0) {
                        cueHitObjectBallThisShot = true;
                        // ── BUG FIX: Only record the first hit during the FIRST
                        //    frame in which the cue contacts an object ball.
                        //    Once recorded, the ID is locked and can never be
                        //    overwritten by collisions in later frames (whose
                        //    per-frame `t` values are not comparable across
                        //    frames).  Within the first frame, the largest `t`
                        //    wins (earliest collision in that frame).
                        if (!firstHitLockedFromPreviousFrame &&
                            currentImpactTime > firstHitTimeThisShot) {
                            firstHitBallIdThisShot = (b1.id == 0) ? b2.id : b1.id;
                            firstHitTimeThisShot = currentImpactTime;
                        }
                    }
                    float impulse = velAlongNormal;
                    b1.vx -= impulse * nx; b1.vy -= impulse * ny;
                    b2.vx += impulse * nx; b2.vy += impulse * ny;
                    if (b1.id == 0 || b2.id == 0) {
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

bool CheckPockets() {
    bool anyPocketed = false;
    bool playedPocketSound = false; // Ensures sound plays only once per frame

    for (auto& b : balls) {
        if (b.isPocketed) continue;

        for (int p = 0; p < 6; ++p) {
            // --- FOOLPROOF FIX 3: Use the Unified Mask for Pocket Detection ---
            // This is now the ONLY test for whether a ball is pocketed.
            if (IsBallTouchingPocketMask_D2D(b, p)) {

                // [+] NEW: Record history
                // We assume the current player (or the one whose turn just finished) "owns" this event
                // This is an approximation for simultaneous potting, but sufficient for Undo.
                bool playerWasOn8 = IsPlayerOnEightBall(currentPlayer);
                g_pocketHistory.push_back({ b.id, currentPlayer, playerWasOn8 });

                // Mark the ball as pocketed
                b.isPocketed = true;
                b.vx = b.vy = 0.0f; // Stop its movement
                pocketedThisTurn.push_back(b.id);
                anyPocketed = true;

                if (b.id == 8) {
                    lastEightBallPocketIndex = p;
                }

                // Play the pocket sound (only once per physics update)
                if (!playedPocketSound) {
                    if (!g_soundEffectsMuted) {
                        PlayGameSound(IDR_WAV_POCKET);
                        //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("pocket.wav")).detach();
                    }
                    //FakeThread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("pocket.wav")).detach();
                    playedPocketSound = true;
                }

                break; // Ball is pocketed, no need to check other pockets for it.
            }
        }
    }
    return anyPocketed;
}

// start gemini fallthrough final

