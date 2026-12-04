// =============================================================================
//  OriginalAIReference.inc - VERBATIM copy of your V76 AI code (AIShotInfo + 24 functions).
//  Used ONLY by Tests/AITests.cpp to prove pool::AIPlayer behaves identically. Not part of the game build.
//  The ONLY edit: the global-scope qualifier in `::cueAngle` / `::shotPower` / `::cueSpinX` / `::cueSpinY` was dropped
//  (the test maps those globals onto a model with macros, which cannot sit behind `::`).
// =============================================================================
struct AIShotInfo {
    bool possible = false;          // Is this shot considered viable?
    Ball* targetBall = nullptr;     // Which ball to hit
    int pocketIndex = -1;           // Which pocket to aim for (0-5)
    D2D1_POINT_2F ghostBallPos = { 0,0 }; // Where cue ball needs to hit target ball
    D2D1_POINT_2F predictedCueEndPos = { 0,0 }; // For positional play
    float angle = 0.0f;             // Calculated shot angle
    float power = 0.0f;             // Calculated shot power
    float score = -9999.0f; // Use a very low initial score
    //float score = -1.0f;            // Score for this shot (higher is better)
    //bool involves8Ball = false;     // Is the target the 8-ball?
    float spinX = 0.0f;
    float spinY = 0.0f;
    bool isBankShot = false;
    bool involves8Ball = false;
};


void AIBreakShot() {
    Ball* cueBall = GetCueBall();
    if (!cueBall) return;

    // This function is called when it's AI's turn for the opening break and state is PRE_BREAK_PLACEMENT.
    // AI will place the cue ball and then plan the shot.
    if (isOpeningBreakShot && currentGameState == PRE_BREAK_PLACEMENT) {
        // Place cue ball in the kitchen randomly
        /*float kitchenMinX = TABLE_LEFT + BALL_RADIUS; // [cite: 1071, 1072, 1587]
        float kitchenMaxX = HEADSTRING_X - BALL_RADIUS; // [cite: 1072, 1078, 1588]
        float kitchenMinY = TABLE_TOP + BALL_RADIUS; // [cite: 1071, 1072, 1588]
        float kitchenMaxY = TABLE_BOTTOM - BALL_RADIUS; // [cite: 1072, 1073, 1589]*/

        // --- AI Places Cue Ball for Break ---
// Decide if placing center or side. For simplicity, let's try placing slightly off-center
// towards one side for a more angled break, or center for direct apex hit.
// A common strategy is to hit the second ball of the rack.

        float placementY = RACK_POS_Y; // Align vertically with the rack center
        float placementX;

        // Randomly choose a side or center-ish placement for variation.
        int placementChoice = rand() % 3; // 0: Left-ish, 1: Center-ish, 2: Right-ish in kitchen

        if (placementChoice == 0) { // Left-ish
            placementX = HEADSTRING_X - (TABLE_WIDTH * 0.05f) - (BALL_RADIUS * (1 + (rand() % 3))); // Place slightly to the left within kitchen
        }
        else if (placementChoice == 2) { // Right-ish
            placementX = HEADSTRING_X - (TABLE_WIDTH * 0.05f) + (BALL_RADIUS * (1 + (rand() % 3))); // Place slightly to the right within kitchen
        }
        else { // Center-ish
            placementX = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.5f; // Roughly center of kitchen
        }
        placementX = std::max(TABLE_LEFT + BALL_RADIUS + 1.0f, std::min(placementX, HEADSTRING_X - BALL_RADIUS - 1.0f)); // Clamp within kitchen X

        bool validPos = false;
        int attempts = 0;
        while (!validPos && attempts < 100) {
            /*cueBall->x = kitchenMinX + static_cast<float>(rand()) / (static_cast<float>(RAND_MAX) / (kitchenMaxX - kitchenMinX)); // [cite: 1589]
            cueBall->y = kitchenMinY + static_cast<float>(rand()) / (static_cast<float>(RAND_MAX) / (kitchenMaxY - kitchenMinY)); // [cite: 1590]
            if (IsValidCueBallPosition(cueBall->x, cueBall->y, true)) { // [cite: 1591]
                validPos = true; // [cite: 1591]*/
                // Try the chosen X, but vary Y slightly to find a clear spot
            cueBall->x = placementX;
            cueBall->y = placementY + (static_cast<float>(rand() % 100 - 50) / 100.0f) * BALL_RADIUS * 2.0f; // Vary Y a bit
            cueBall->y = std::max(TABLE_TOP + BALL_RADIUS + 1.0f, std::min(cueBall->y, TABLE_BOTTOM - BALL_RADIUS - 1.0f)); // Clamp Y

            if (IsValidCueBallPosition(cueBall->x, cueBall->y, true /* behind headstring */)) {
                validPos = true;
            }
            attempts++; // [cite: 1592]
        }
        if (!validPos) {
            // Fallback position
            /*cueBall->x = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.5f; // [cite: 1071, 1078, 1593]
            cueBall->y = (TABLE_TOP + TABLE_BOTTOM) * 0.5f; // [cite: 1071, 1073, 1594]
            if (!IsValidCueBallPosition(cueBall->x, cueBall->y, true)) { // [cite: 1594]
                cueBall->x = HEADSTRING_X - BALL_RADIUS * 2; // [cite: 1072, 1078, 1594]
                cueBall->y = RACK_POS_Y; // [cite: 1080, 1595]
            }
        }
        cueBall->vx = 0; // [cite: 1595]
        cueBall->vy = 0; // [cite: 1596]

        // Plan a break shot: aim at the center of the rack (apex ball)
        float targetX = RACK_POS_X; // [cite: 1079] Aim for the apex ball X-coordinate
        float targetY = RACK_POS_Y; // [cite: 1080] Aim for the apex ball Y-coordinate

        float dx = targetX - cueBall->x; // [cite: 1599]
        float dy = targetY - cueBall->y; // [cite: 1600]
        float shotAngle = atan2f(dy, dx); // [cite: 1600]
        float shotPowerValue = MAX_SHOT_POWER; // [cite: 1076, 1600] Use MAX_SHOT_POWER*/

            cueBall->x = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.75f; // A default safe spot in kitchen
            cueBall->y = RACK_POS_Y;
        }
        cueBall->vx = 0; cueBall->vy = 0;

        // --- AI Plans the Break Shot ---
        float targetX, targetY;
        // If cue ball is near center of kitchen width, aim for apex.
        // Otherwise, aim for the second ball on the side the cue ball is on (for a cut break).
        float kitchenCenterRegion = (HEADSTRING_X - TABLE_LEFT) * 0.3f; // Define a "center" region
        if (std::abs(cueBall->x - (TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) / 2.0f)) < kitchenCenterRegion / 2.0f) {
            // Center-ish placement: Aim for the apex ball (ball ID 1 or first ball in rack)
            targetX = RACK_POS_X; // Apex ball X
            targetY = RACK_POS_Y; // Apex ball Y
        }
        else {
            // Side placement: Aim to hit the "second" ball of the rack for a wider spread.
            // This is a simplification. A more robust way is to find the actual second ball.
            // For now, aim slightly off the apex towards the side the cue ball is on.
            targetX = RACK_POS_X + BALL_RADIUS * 2.0f * 0.866f; // X of the second row of balls
            targetY = RACK_POS_Y + ((cueBall->y > RACK_POS_Y) ? -BALL_RADIUS : BALL_RADIUS); // Aim at the upper or lower of the two second-row balls
        }

        float dx = targetX - cueBall->x;
        float dy = targetY - cueBall->y;
        float shotAngle = atan2f(dy, dx);
        float shotPowerValue = MAX_SHOT_POWER * (0.9f + (rand() % 11) / 100.0f); // Slightly vary max power

        // Store planned shot details for the AI
        /*aiPlannedShotDetails.angle = shotAngle; // [cite: 1102, 1601]
        aiPlannedShotDetails.power = shotPowerValue; // [cite: 1102, 1601]
        aiPlannedShotDetails.spinX = 0.0f; // [cite: 1102, 1601] No spin for a standard power break
        aiPlannedShotDetails.spinY = 0.0f; // [cite: 1103, 1602]
        aiPlannedShotDetails.isValid = true; // [cite: 1103, 1602]*/

        aiPlannedShotDetails.angle = shotAngle;
        aiPlannedShotDetails.power = shotPowerValue;
        aiPlannedShotDetails.spinX = 0.0f; // No spin for break usually
        aiPlannedShotDetails.spinY = 0.0f;
        aiPlannedShotDetails.isValid = true;

        // Update global cue parameters for immediate visual feedback if DrawAimingAids uses them
        /*cueAngle = aiPlannedShotDetails.angle;      // [cite: 1109, 1603] Update global cueAngle
        shotPower = aiPlannedShotDetails.power;     // [cite: 1109, 1604] Update global shotPower
        cueSpinX = aiPlannedShotDetails.spinX;    // [cite: 1109]
        cueSpinY = aiPlannedShotDetails.spinY;    // [cite: 1110]*/

        cueAngle = aiPlannedShotDetails.angle;
        shotPower = aiPlannedShotDetails.power;
        cueSpinX = aiPlannedShotDetails.spinX;
        cueSpinY = aiPlannedShotDetails.spinY;

        // Set up for AI display via GameUpdate
        /*aiIsDisplayingAim = true;                   // [cite: 1104] Enable AI aiming visualization
        aiAimDisplayFramesLeft = AI_AIM_DISPLAY_DURATION_FRAMES; // [cite: 1105] Set duration for display

        currentGameState = AI_THINKING; // [cite: 1081] Transition to AI_THINKING state.
                                        // GameUpdate will handle the aiAimDisplayFramesLeft countdown
                                        // and then execute the shot using aiPlannedShotDetails.
                                        // isOpeningBreakShot will be set to false within ApplyShot.

        // No immediate ApplyShot or sound here; GameUpdate's AI execution logic will handle it.*/

        aiIsDisplayingAim = true;
        aiAimDisplayFramesLeft = AI_AIM_DISPLAY_DURATION_FRAMES;
        currentGameState = AI_THINKING; // State changes to AI_THINKING, GameUpdate will handle shot execution after display
        aiTurnPending = false;

        return; // The break shot is now planned and will be executed by GameUpdate
    }

    // 2. If not in PRE_BREAK_PLACEMENT (e.g., if this function were called at other times,
    //    though current game logic only calls it for PRE_BREAK_PLACEMENT)
    //    This part can be extended if AIBreakShot needs to handle other scenarios.
    //    For now, the primary logic is above.
}

// --- Helper Functions ---


void AIPlaceCueBall() {
    Ball* cue = GetCueBall();
    if (!cue) return;

    AIShotInfo bestOverallShot;
    bestOverallShot.score = -99999.0f; // Use a very low starting score
    D2D1_POINT_2F bestCuePos = { 0, 0 };
    bool foundValidPlacement = false;

    // Define a grid to check for potential cue ball positions.
    // Grid density changes with AI difficulty for faster/smarter placement.
    int gridSize = 10; // Medium difficulty
    if (aiDifficulty == EASY) gridSize = 7;
    if (aiDifficulty == HARD) gridSize = 16;

    float stepX = TABLE_WIDTH / gridSize;
    float stepY = TABLE_HEIGHT / gridSize;

    // Iterate over the grid to find the best spot
    for (int i = 0; i <= gridSize; ++i) {
        for (int j = 0; j <= gridSize; ++j) {
            float candidateX = TABLE_LEFT + i * stepX;
            float candidateY = TABLE_TOP + j * stepY;

            // Ensure the candidate spot is valid (not on another ball or out of bounds)
            if (!IsValidCueBallPosition(candidateX, candidateY, false)) {
                continue;
            }

            // Temporarily move the cue ball to this candidate spot to evaluate shots from there
            float originalX = cue->x;
            float originalY = cue->y;
            cue->x = candidateX;
            cue->y = candidateY;

            // Find the best possible shot the AI can make from this spot
            // Determine the best shot based on the current game type
            AIShotInfo shotFromHere;

            if (currentGameType == GameType::EIGHT_BALL_MODE) {
                shotFromHere = AIFindBestShot_8Ball();
            }
            else if (currentGameType == GameType::NINE_BALL) {
                shotFromHere = AIFindBestShot_NineBall();
            }
            else { // Assumes STRAIGHT_POOL
                shotFromHere = AIFindBestShot_StraightPool();
            }
            //AIShotInfo shotFromHere = AIFindBestShot();

            // If the shot from here is better than any found so far, store it
            if (shotFromHere.possible && shotFromHere.score > bestOverallShot.score) {
                bestOverallShot = shotFromHere;
                bestCuePos = { candidateX, candidateY };
                foundValidPlacement = true;
            }

            // Restore the cue ball's position for the next grid check
            cue->x = originalX;
            cue->y = originalY;
        }
    }

    // After checking all spots, move the cue ball to the best one found
    if (foundValidPlacement) {
        cue->x = bestCuePos.x;
        cue->y = bestCuePos.y;
    }
    else {
        // Fallback if no shots are possible from anywhere (highly unlikely)
        // Use the old RespawnCueBall logic to just find any valid spot.
        RespawnCueBall(false);
    }

    cue->vx = 0;
    cue->vy = 0;
}

/*// Moves the cue ball to a legal "ball in hand" position for the AI.
void AIPlaceCueBall() {
    Ball* cue = GetCueBall();
    if (!cue) return;

    // Simple strategy: place back behind the headstring at the standard break spot
    cue->x = TABLE_LEFT + TABLE_WIDTH * 0.15f;
    cue->y = RACK_POS_Y;
    cue->vx = cue->vy = 0.0f;
}*/

// --- Helper Function for Line Segment Intersection ---
// Finds intersection point of line segment P1->P2 and line segment P3->P4
// Returns true if they intersect, false otherwise. Stores intersection point in 'intersection'.

void AIFindBankShots(Ball* targetBall, std::vector<AIShotInfo>& possibleShots) {
    if (!targetBall) return;
    Ball* cue = GetCueBall();
    if (!cue) return;

    // --- NEW: Use the EXACT 12-segment chamfered rim geometry from physics ---
    D2D1_POINT_2F vertices[12] = {
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE }, { TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS },
        { TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE }, { TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS },
        { TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE },
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }
    };
    D2D1_POINT_2F segments[12][2] = {
        { vertices[1], vertices[2] }, { vertices[2], vertices[3] },
        { vertices[3], vertices[11] }, { vertices[11], vertices[10] },
        { vertices[10], vertices[4] }, { vertices[4], vertices[5] },
        { vertices[5], vertices[6] }, { vertices[6], vertices[7] },
        { vertices[7], vertices[9] }, { vertices[9], vertices[8] },
        { vertices[8], vertices[0] }, { vertices[0], vertices[1] }
    };
    // --- END NEW GEOMETRY ---

    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };

    for (int p = 0; p < 6; ++p) { // For each pocket
        D2D1_POINT_2F pocketPos = pocketPositions[p];
        D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(p, targetBall, cue);

        for (int r = 0; r < 12; ++r) { // For each of the 12 rail segments
            D2D1_POINT_2F p1 = segments[r][0];
            D2D1_POINT_2F p2 = segments[r][1];

            // Reflect aim target across the line of the rail segment
            D2D1_POINT_2F virtualPocket, bouncePoint;
            float dx = p2.x - p1.x;
            float dy = p2.y - p1.y;
            float lenSq = dx * dx + dy * dy;
            if (lenSq < 1e-6f) continue;

            // Vector from p1 to aim target
            float px = aimTargetPos.x - p1.x;
            float py = aimTargetPos.y - p1.y;

            // Projection of (px, py) onto (dx, dy)
            float t = (px * dx + py * dy) / lenSq;

            // Closest point on line to aim target
            float cx = p1.x + t * dx;
            float cy = p1.y + t * dy;

            // True reflection across arbitrary segment
            virtualPocket = { 2.0f * cx - aimTargetPos.x, 2.0f * cy - aimTargetPos.y };

            if (!LineSegmentIntersection(targetPos, virtualPocket, p1, p2, bouncePoint)) {
                continue; // No intersection on this *segment*
            }

            // Now we have a valid bouncePoint on a valid chamfered rail segment
            D2D1_POINT_2F ghostBallForBank = CalculateGhostBallPos(targetBall, bouncePoint); // Aim for the bounce point

            // Path Checks (same for both modes)
            if (IsPathClear({ cue->x, cue->y }, ghostBallForBank, cue->id, targetBall->id) &&
                IsPathClear(targetPos, bouncePoint, targetBall->id, -1) &&
                IsPathClear(bouncePoint, aimTargetPos, targetBall->id, -1))
            {
                // --- Evaluate using the correct function based on game mode ---
                AIShotInfo bankCand;
                bool is9BallBank = false;
                if (currentGameType == GameType::EIGHT_BALL_MODE) {
                    bankCand = EvaluateShot_8Ball(targetBall, p, true);
                }
                else if (currentGameType == GameType::NINE_BALL) {
                    bankCand = EvaluateShot_NineBall(targetBall, p, true, false); // isBank=true, isCombo=false
                    is9BallBank = true;
                }
                else { // STRAIGHT_POOL
                    bankCand = EvaluateShot_StraightPool(targetBall, p, true);
                }

                if (bankCand.possible) {
                    possibleShots.push_back(bankCand);
                }
            }
        }
    }
}

//[00000]
/*// --- REPLACED: Foolproof Bank Shot Calculation ---
void AIFindBankShots(Ball* targetBall, std::vector<AIShotInfo>& possibleShots) {
    if (!targetBall) return;
    Ball* cue = GetCueBall();
    if (!cue) return;

    // Define the 4 primary rail lines for one-cushion banks.
    const D2D1_POINT_2F railLines[4][2] = {
        { {TABLE_LEFT, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_RIGHT, TABLE_TOP + INNER_RIM_THICKNESS} },         // Top rail line
        { {TABLE_LEFT, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT, TABLE_BOTTOM - INNER_RIM_THICKNESS} },     // Bottom rail line
        { {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP}, {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM} },        // Left rail line
        { {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM} },      // Right rail line
    };

    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };

    for (int p = 0; p < 6; ++p) {
        D2D1_POINT_2F pocketPos = pocketPositions[p];

        for (int r = 0; r < 4; ++r) {
            D2D1_POINT_2F p1 = railLines[r][0];

            D2D1_POINT_2F virtualPocket;
            if (r < 2) { // Horizontal rails
                virtualPocket = { pocketPos.x, 2 * p1.y - pocketPos.y };
            }
            else {     // Vertical rails
                virtualPocket = { 2 * p1.x - pocketPos.x, pocketPos.y };
            }

            D2D1_POINT_2F bouncePoint;
            if (!LineSegmentIntersection(targetPos, virtualPocket, railLines[r][0], railLines[r][1], bouncePoint)) {
                continue;
            }

            // Validate that the bounce point is on a hittable part of the cushion (not in a pocket jaw)
            bool bouncePointIsSafe = true;
            for (int pocketIdx = 0; pocketIdx < 6; ++pocketIdx) {
                if (GetDistanceSq(bouncePoint.x, bouncePoint.y, pocketPositions[pocketIdx].x, pocketPositions[pocketIdx].y) < pow(GetPocketVisualRadius(pocketIdx) * 1.5f, 2)) {
                    bouncePointIsSafe = false;
                    break;
                }
            }
            if (!bouncePointIsSafe) continue;

            // Check if all paths for the bank shot are clear
            if (!IsPathClear(targetPos, bouncePoint, targetBall->id, -1) ||
                !IsPathClear(bouncePoint, pocketPos, targetBall->id, -1)) {
                continue;
            }

            D2D1_POINT_2F ghostBallForBank = CalculateGhostBallPos(targetBall, bouncePoint);

            if (IsPathClear({ cue->x, cue->y }, ghostBallForBank, cue->id, targetBall->id)) {
                // If all checks pass, evaluate this bank shot
                AIShotInfo bankCand = EvaluateShot(targetBall, p, true);
                if (bankCand.possible) {
                    possibleShots.push_back(bankCand);
                }
            }
        }
    }
}*/

// --- NEW: AI Bank Shot Calculation ---
/*void AIFindBankShots(Ball* targetBall, std::vector<AIShotInfo>& possibleShots) {
    if (!targetBall) return;
    Ball* cue = GetCueBall();
    if (!cue) return;

    // Define the 6 primary rail cushions for banking (simplified for clarity)
    const D2D1_POINT_2F railCushions[6][2] = {
        { {TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS}, {TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS} },         // Top
        { {TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS}, {TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS} },     // Bottom
        { {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE}, {TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE} },        // Left
        { {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE}, {TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE} },      // Right
    };
    // Normals for each cushion (pointing inwards)
    const D2D1_POINT_2F railNormals[4] = { {0, 1}, {0, -1}, {1, 0}, {-1, 0} };

    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };

    for (int p = 0; p < 6; ++p) { // Iterate through all pockets
        D2D1_POINT_2F pocketPos = pocketPositions[p];

        for (int r = 0; r < 4; ++r) { // Iterate through the 4 main rail lines
            D2D1_POINT_2F railLinePoint = railCushions[r][0]; // A point on the rail line

            // Reflect the pocket's position across the rail line to create a "virtual pocket"
            D2D1_POINT_2F virtualPocket;
            if (r < 2) { // Horizontal rails (Top/Bottom)
                virtualPocket = { pocketPos.x, 2 * railLinePoint.y - pocketPos.y };
            }
            else {     // Vertical rails (Left/Right)
                virtualPocket = { 2 * railLinePoint.x - pocketPos.x, pocketPos.y };
            }

            // Find intersection of line (target -> virtual pocket) with the actual rail segment
            D2D1_POINT_2F bouncePoint;
            if (!LineSegmentIntersection(targetPos, virtualPocket, railCushions[r][0], railCushions[r][1], bouncePoint)) {
                continue; // The calculated bounce point isn't on the physical cushion segment.
            }

            // Check if the bank shot paths are clear
            if (!IsPathClear(targetPos, bouncePoint, targetBall->id, -1) ||
                !IsPathClear(bouncePoint, pocketPos, targetBall->id, -1)) {
                continue;
            }

            // Now, determine the ghost ball position to send the target ball to the bounce point
            D2D1_POINT_2F ghostBallForBank = CalculateGhostBallPos(targetBall, bouncePoint);

            // Finally, check if the path from the cue ball to this ghost ball is clear
            if (IsPathClear({ cue->x, cue->y }, ghostBallForBank, cue->id, targetBall->id)) {
                AIShotInfo bankShot;
                bankShot.possible = true;
                bankShot.targetBall = targetBall;
                bankShot.pocketIndex = p;
                bankShot.isBankShot = true;
                bankShot.involves8Ball = (targetBall->id == 8);

                // Calculate angle and power for this bank shot
                float dx = ghostBallForBank.x - cue->x;
                float dy = ghostBallForBank.y - cue->y;
                bankShot.angle = atan2f(dy, dx);

                float cueToGhostDist = GetDistance(cue->x, cue->y, ghostBallForBank.x, ghostBallForBank.y);
                float targetToBounceDist = GetDistance(targetPos.x, targetPos.y, bouncePoint.x, bouncePoint.y);
                float bounceToPocketDist = GetDistance(bouncePoint.x, bouncePoint.y, pocketPos.x, pocketPos.y);

                bankShot.power = CalculateShotPower(cueToGhostDist, targetToBounceDist + bounceToPocketDist);
                bankShot.power = std::clamp(bankShot.power * 1.25f, 0.2f, MAX_SHOT_POWER); // Banks need extra power

                // Score the shot (banks are harder, so they get a lower base score)
                bankShot.score = 750.0f - (cueToGhostDist + (targetToBounceDist + bounceToPocketDist) * 1.8f);

                possibleShots.push_back(bankShot);
            }
        }
    }
}*/

// Helper function to evaluate the quality of the table layout from the cue ball's perspective.
// A higher score means a better "leave" with more options for the next shot.
float EvaluateTableState(int player, Ball* cueBall) {
    if (!cueBall) return 0.0f;
    float score = 0.0f;
    const BallType targetType = (player == 1) ? player1Info.assignedType : player2Info.assignedType;

    for (Ball& b : balls) {
        // Only consider own balls that are on the table
        if (b.isPocketed || b.id == 0 || b.type != targetType) continue;

        // Check for clear shots to any pocket
        for (int p = 0; p < 6; ++p) {
            D2D1_POINT_2F ghostPos = CalculateGhostBallPos(&b, pocketPositions[p]);
            //D2D1_POINT_2F ghostPos = CalculateGhostBallPos(&b, p);
            if (IsPathClear(D2D1::Point2F(cueBall->x, cueBall->y), ghostPos, cueBall->id, b.id)) {
                // Bonus for having any open, pottable shot
                score += 50.0f;
            }
        }
    }
    return score;
}

//orig
D2D1_POINT_2F GetPocketAimTarget(int p) {
    D2D1_POINT_2F pos = pocketPositions[p];
    float inset = INNER_RIM_THICKNESS + 5.0f; // 20.0f inset keeps the aim strictly in the playable felt
    switch (p) {
    case 0: return { pos.x + inset, pos.y + inset };
    case 1: return { pos.x, pos.y + inset };
    case 2: return { pos.x - inset, pos.y + inset };
    case 3: return { pos.x + inset, pos.y - inset };
    case 4: return { pos.x, pos.y - inset };
    case 5: return { pos.x - inset, pos.y - inset };
    }
    return pos;
}
//start 8ball fix
/*D2D1_POINT_2F GetPocketAimTarget(int p) {
    D2D1_POINT_2F pos = pocketPositions[p];
    // [+] BUG FIX: The sweet-spot must be INSIDE the pocket hole (past the
    // center), not inside the playable felt. The old code used a +20.0f inset
    // which placed the aim point on the felt, causing the AI to miss straight
    // shots entirely and accidentally foul by hitting other balls. A -15.0f
    // inset places the aim point deep in the pocket throat, ensuring the ball
    // falls in.
    float deepInset = -15.0f;
    switch (p) {
    case 0: return { pos.x + deepInset, pos.y + deepInset };
    case 1: return { pos.x, pos.y + deepInset };
    case 2: return { pos.x - deepInset, pos.y + deepInset };
    case 3: return { pos.x + deepInset, pos.y - deepInset };
    case 4: return { pos.x, pos.y - deepInset };
    case 5: return { pos.x - deepInset, pos.y - deepInset };
    }
    return pos;
}*/
//end 8ball fix

// ============================================================================
// NEW FUNCTION: ComputeAdaptiveAimTarget
// ============================================================================
// Smoothly blends between the "sweet-spot" inset and the raw pocket center.
D2D1_POINT_2F ComputeAdaptiveAimTarget(int pocketIndex, Ball* targetBall, Ball* cueBall) {
    D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F sweetSpotPos = GetPocketAimTarget(pocketIndex);

    // Fallback: if either ball pointer is null, return original sweet-spot
    if (!targetBall || !cueBall) return sweetSpotPos;

    // ── PASS 1 ── Determine the approximate cut angle 
    float dx_tp = pocketPos.x - targetBall->x;
    float dy_tp = pocketPos.y - targetBall->y;
    float dist_tp = sqrtf(dx_tp * dx_tp + dy_tp * dy_tp);
    if (dist_tp < 1e-4f) return pocketPos;

    // Preliminary ghost-ball using raw pocket centre
    D2D1_POINT_2F prelimGhost = {
        targetBall->x - (dx_tp / dist_tp) * (BALL_RADIUS * 2.0f),
        targetBall->y - (dy_tp / dist_tp) * (BALL_RADIUS * 2.0f)
    };

    // Approach vectors
    float vCueX = prelimGhost.x - cueBall->x;
    float vCueY = prelimGhost.y - cueBall->y;
    float vObjX = dx_tp;
    float vObjY = dy_tp;
    float magCue = sqrtf(vCueX * vCueX + vCueY * vCueY);
    float magObj = dist_tp;

    if (magCue < 1e-4f || magObj < 1e-4f) return sweetSpotPos;

    // Cosine of the cut angle
    float dot = (vCueX * vObjX + vCueY * vObjY) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    // ── PASS 2 ── Blend aim target based on cut angle 
    const float STRAIGHT_THRESHOLD = PI * 0.08f;  // ≈ 14.4°
    const float CUT_THRESHOLD = PI * 0.25f;  // ≈ 45°
    float blend;

    if (cutAngle <= STRAIGHT_THRESHOLD) {
        blend = 1.0f; // fully sweet-spot
    }
    else if (cutAngle >= CUT_THRESHOLD) {
        blend = 0.0f; // fully pocket centre
    }
    else {
        // Hermite smoothstep for a seamless C1-continuous transition
        float t = (cutAngle - STRAIGHT_THRESHOLD) / (CUT_THRESHOLD - STRAIGHT_THRESHOLD);
        blend = 1.0f - (t * t * (3.0f - 2.0f * t));
    }

    // Linear interpolation between pocket centre and sweet-spot
    return {
        pocketPos.x + (sweetSpotPos.x - pocketPos.x) * blend,
        pocketPos.y + (sweetSpotPos.y - pocketPos.y) * blend
    };
}


// --- REPLACED: Sophisticated Physics-Based Power Calculation ---
// Calculates shot power using a model that better accounts for energy loss over distance.
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank) {
    float target_leg_power = 2.8f * sqrtf(targetToPocketDist);
    float cue_leg_power = 2.2f * sqrtf(cueToGhostDist);
    float total_power_units = cue_leg_power + target_leg_power;

    if (isBank) {
        total_power_units *= 1.7f;
    }

    float max_possible_units = 2.5f * sqrtf(TABLE_WIDTH) + 2.0f * sqrtf(TABLE_HEIGHT);
    float power_ratio = std::clamp(total_power_units / (max_possible_units * 0.85f), 0.0f, 1.0f);

    // FIX: Ensure AI uses professional maximum strength for clear shots. 
    // 8.5f minimum guarantees the ball won't just be "nudged".
    const float MIN_POWER_OUTPUT = 8.5f;
    float finalPower = MIN_POWER_OUTPUT + power_ratio * (MAX_SHOT_POWER - MIN_POWER_OUTPUT);

    return std::clamp(finalPower, 8.5f, MAX_SHOT_POWER);
}

/*// --- REPLACED: Sophisticated Physics-Based Power Calculation ---
// Calculates shot power using a model that better accounts for energy loss over distance.
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank) {
    // A more physical model: Required energy (and thus power) is not linear with distance due to friction.
    // A square root model provides a more realistic power curve that ramps up for long shots.

    // Part 1: Power needed for the target ball to travel to the pocket after being hit.
    // This is the baseline energy that must be transferred.
    float target_leg_power = 2.5f * sqrt(targetToPocketDist);

    // Part 2: Power needed for the cue ball to reach the target with enough energy left to transfer.
    float cue_leg_power = 2.0f * sqrt(cueToGhostDist);

    // The total power is the sum of the power needed for both legs of the journey.
    float total_power_units = cue_leg_power + target_leg_power;

    // Apply a significant multiplier for bank shots, which lose a lot of energy.
    if (isBank) {
        total_power_units *= 1.5f;
    }

    // Now, we scale these calculated "power units" to the game's actual [0, MAX_SHOT_POWER] range.
    // First, find a reasonable maximum for our power units (e.g., a long shot across the diagonal).
    float max_possible_units = 2.5f * sqrt(TABLE_WIDTH) + 2.0f * sqrt(TABLE_HEIGHT); // Theoretical max for scaling

    // Calculate the power as a ratio of the required units vs the max possible.
    float power_ratio = std::clamp(total_power_units / (max_possible_units * 0.9f), 0.0f, 1.0f);

    // Map this ratio to the game's power range, starting from a higher minimum base power.
    const float MIN_POWER_OUTPUT = 3.5f;
    float finalPower = MIN_POWER_OUTPUT + power_ratio * (MAX_SHOT_POWER - MIN_POWER_OUTPUT);

    return std::clamp(finalPower, 2.5f, MAX_SHOT_POWER);
}*/

//[00000]
/*// --- REPLACED: Sophisticated Power Calculation ---
// Calculates a realistic shot power based on distance and shot type, with enhanced strength for long shots.
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank) {
    // 1. Calculate the total distance the energy needs to cover.
    float totalDist = cueToGhostDist + targetToPocketDist;

    // 2. Establish a higher base power to overcome initial friction and ensure short taps are firm.
    const float min_power = 12.5f; // Increased from 2.0f to give all shots more "punch".
    const float max_power_scale = 15.0f; // The maximum power to add based on distance.

    // 3. Use a non-linear (quadratic) scaling for distance.
    // This makes the power increase much more significantly for longer shots compared to shorter ones.
    float distance_ratio = totalDist / (TABLE_WIDTH * 1.5f);
    float power = min_power + (distance_ratio * distance_ratio) * max_power_scale;

    // 4. Apply a more significant multiplier for bank shots.
    // Bank shots lose considerable energy at the cushion and require significantly more initial force.
    if (isBank) {
        power *= 1.45f; // Increased from 1.35f
    }

    // 5. Add a slight random variation to make the AI feel less robotic.
    power *= (0.98f + (rand() % 5) / 100.0f); // Tighter +/- 2% variation for consistency

    // 6. Clamp the final value to the game's absolute maximum.
    return std::clamp(power, 2.0f, MAX_SHOT_POWER);
}*/

/*// --- REPLACED: Sophisticated Power Calculation ---
// Calculates a realistic shot power based on distance and shot type.
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank) {
    // 1. Calculate the total distance the energy needs to cover.
    float totalDist = cueToGhostDist + targetToPocketDist;

    // 2. Base power on a linear scale related to table width. This provides a consistent base.
    // A shot across the table needs significant power. A short tap needs very little.
    const float min_power_base = 2.0f;
    const float max_power_base = 10.0f;
    float power = min_power_base + (totalDist / (TABLE_WIDTH * 1.5f)) * (max_power_base - min_power_base);

    // 3. Apply multipliers for specific shot types that require more force.
    if (isBank) {
        power *= 1.35f; // Bank shots lose energy at the cushion and need significantly more power.
    }

    // 4. Add a slight random variation to make the AI feel less robotic.
    power *= (0.97f + (rand() % 7) / 100.0f); // +/- 3% variation

    // 5. Clamp the final value to the game's limits.
    return std::clamp(power, 1.5f, MAX_SHOT_POWER);
}*/

/*// Enhanced power calculation for more realistic and impactful shots.
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist)
{
    constexpr float TABLE_DIAG = 900.0f;

    // Base power on a combination of cue travel and object ball travel.
    float powerRatio = std::clamp(cueToGhostDist / (TABLE_WIDTH * 0.7f), 0.0f, 1.0f);
    // Give more weight to the object ball's travel distance.
    powerRatio += std::clamp(targetToPocketDist / TABLE_DIAG, 0.0f, 1.0f) * 0.8f;
    powerRatio = std::clamp(powerRatio, 0.0f, 1.0f);

    // Use a more aggressive cubic power curve. This keeps power low for taps but ramps up very fast.
    powerRatio = powerRatio * powerRatio * powerRatio;

    // Heavily bias towards high power. The AI will start shots at 50% power and go up.
    const float MIN_POWER = MAX_SHOT_POWER * 0.50f;
    float power = MIN_POWER + powerRatio * (MAX_SHOT_POWER - MIN_POWER);

    // For very long shots, just use full power to ensure the ball gets there and for break-out potential.
    if (cueToGhostDist + targetToPocketDist > TABLE_DIAG * 0.85f) {
        power = MAX_SHOT_POWER;
    }

    return std::clamp(power, 0.2f, MAX_SHOT_POWER);
}*/


// NEW
AIShotInfo EvaluateShot_8Ball(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath /*= false*/) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 8);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // Relaxed path check uses a smaller clearance tube to find shots the strict pass missed.
    // Penalised in score so strict shots are always preferred.
    const float pathMult = relaxedPath ? 1.72f : 2.02f;

    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id, pathMult)) return shotInfo;
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1, pathMult))     return shotInfo;

    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);
    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    // Difficulty-scaled cut-angle limits: EASY ≈72°, MEDIUM ≈79°, HARD ≈85°
    float maxCutAngle = (aiDifficulty == EASY) ? (PI * 0.40f) :
        (aiDifficulty == MEDIUM) ? (PI * 0.44f) : (PI * 0.47f);
    float minCutScore = (aiDifficulty == EASY) ? 0.18f :
        (aiDifficulty == MEDIUM) ? 0.12f : 0.07f;

    if (cutAngle > maxCutAngle) return shotInfo;
    float cutScore = std::max(0.0f, 1.0f - cutAngle / maxCutAngle);
    if (cutScore < minCutScore) return shotInfo;

    float distancePenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distancePenalty;
    if (relaxedPath)          shotInfo.score -= 80.0f;  // Prefer strict-path shots
    if (isBank)               shotInfo.score -= 500.0f;
    if (shotInfo.involves8Ball) shotInfo.score += 150.0f;

    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);

    // No spin: avoids the small velocity-component deflection that was causing misses
    shotInfo.spinX = 0.0f;
    shotInfo.spinY = 0.0f;

    shotInfo.possible = true;
    return shotInfo;
}

//[00000]
// --- REPLACED: Advanced Shot Evaluation with Cut Angle Penalty ---
/*AIShotInfo EvaluateShot_8Ball(Ball* targetBall, int pocketIndex, bool isBank) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 8);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // 1. Core Industry Algorithm: Pure Ghost Ball Calculation
    // We aim for an Adaptive Aim Target to ensure straight-line shots do not clip physical walls,
    // while cut-shots dynamically adapt to use the proper geometric pocket center.
    D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };

    // Ghost Ball center is exactly 2.0 radii away from target center on the aim line
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    // 2. Physics-Informed Path Checks
    // Check line-of-sight from Cue to Ghost position
    if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id)) return shotInfo;

    // Check line-of-sight from Target Ball to Pocket (skipped for Bank shots)
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) return shotInfo;

    // 3. Cut-Angle Feasibility Analysis (Professional EV Scoring)
    // We calculate the vectors of the two legs of the shot to determine difficulty.
    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);

    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    // Dot product to find the cosine of the cut angle
    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    // Pruning: Impossible to cut more than ~81 degrees effectively
    if (cutAngle > (PI * 0.45f)) return shotInfo;

    // Calculate Cut Score: 1.0 is straight-in
    float cutScore = std::max(0.0f, 1.0f - cutAngle / (PI * 0.45f));

    // Pruning: Ignore shots that are physically improbable (extremely thin cuts)
    if (cutScore < 0.15f) return shotInfo;

    // 4. Final Heuristic Scoring
    // Higher score = more desirable shot. Factors in cut feasibility and distance.
    float distancePenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distancePenalty;

    // Apply adjustments for specific game scenarios
    if (isBank) shotInfo.score -= 500.0f; // Banks are higher risk
    if (shotInfo.involves8Ball) shotInfo.score += 150.0f; // Priority for the win

    // 5. Shot Parameter Generation
    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);

    // --- NEW: Rudimentary English Spin Logic ---
    if (!isBank && cutAngle < PI * 0.15f) {
        shotInfo.spinY = -0.65f; // Draw (backspin) for straight shots to avoid scratching
        shotInfo.power = std::clamp(shotInfo.power * 1.15f, 0.0f, MAX_SHOT_POWER);
    }
    else if (!isBank && cutAngle >= PI * 0.15f && cutAngle < PI * 0.35f) {
        shotInfo.spinY = 0.45f;  // Follow (topspin) for moderate cuts
        shotInfo.spinX = 0.0f;
    }
    else {
        shotInfo.spinX = 0.0f;
        shotInfo.spinY = 0.0f;
    }

    shotInfo.possible = true;
    return shotInfo;
}*/


AIShotInfo EvaluateShot_StraightPool(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath /*= false*/) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    const float pathMult = relaxedPath ? 1.72f : 2.02f;

    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id, pathMult)) return shotInfo;
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1, pathMult))     return shotInfo;

    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);
    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    float maxCutAngle = (aiDifficulty == EASY) ? (PI * 0.40f) :
        (aiDifficulty == MEDIUM) ? (PI * 0.44f) : (PI * 0.47f);
    float minCutScore = (aiDifficulty == EASY) ? 0.18f :
        (aiDifficulty == MEDIUM) ? 0.12f : 0.07f;

    if (cutAngle > maxCutAngle) return shotInfo;
    float cutScore = std::max(0.0f, 1.0f - cutAngle / maxCutAngle);
    if (cutScore < minCutScore) return shotInfo;

    float distancePenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distancePenalty;
    if (relaxedPath) shotInfo.score -= 80.0f;
    if (isBank)      shotInfo.score -= 500.0f;

    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);
    shotInfo.spinX = 0.0f;
    shotInfo.spinY = 0.0f;
    shotInfo.possible = true;
    return shotInfo;
}

// --- NEW: Straight Pool Shot Evaluation ---
// Simplified scoring: Focus on making *any* ball and leaving cue well.
/*AIShotInfo EvaluateShot_StraightPool(Ball* targetBall, int pocketIndex, bool isBank) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // 1. Core Industry Algorithm: Pure Ghost Ball Calculation
    D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    // 2. Physics-Informed Path Checks
    if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id)) return shotInfo;
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) return shotInfo;

    // 3. Cut-Angle Feasibility Analysis (Professional EV Scoring)
    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);

    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    if (cutAngle > (PI * 0.45f)) return shotInfo;

    float cutScore = std::max(0.0f, 1.0f - cutAngle / (PI * 0.45f));

    // Pruning: Ignore shots that are physically improbable (extremely thin cuts)
    if (cutScore < 0.15f) return shotInfo;

    // 4. Final Heuristic Scoring
    float distPenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distPenalty;

    if (isBank) shotInfo.score -= 500.0f;

    // 5. Shot Parameter Generation (Position Play is still determined by the caller)
    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);

    // --- NEW: Rudimentary English Spin Logic ---
    if (!isBank && cutAngle < PI * 0.15f) {
        shotInfo.spinY = -0.65f; // Draw (backspin) for straight shots
        shotInfo.power = std::clamp(shotInfo.power * 1.15f, 0.0f, MAX_SHOT_POWER);
    }
    else if (!isBank && cutAngle >= PI * 0.15f && cutAngle < PI * 0.35f) {
        shotInfo.spinY = 0.45f;  // Follow (topspin)
        shotInfo.spinX = 0.0f;
    }
    else {
        shotInfo.spinX = 0.0f;
        shotInfo.spinY = 0.0f;
    }

    shotInfo.possible = true;
    return shotInfo;
}*/

// --- NEW: Straight Pool Table State Evaluation ---
// Scores based on how many easy shots are available from the cue position.
float EvaluateTableState_StraightPool(Ball* cueBall) {
    if (!cueBall) return 0.0f;
    float score = 0.0f;
    int potentialShots = 0;

    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue; // Skip cue and pocketed

        // Check for clear shots to any pocket for this ball
        for (int p = 0; p < 6; ++p) {
            D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(p, &b, cueBall);
            D2D1_POINT_2F ghostPos = CalculateGhostBallPos(&b, aimTargetPos);
            if (IsPathClear({ cueBall->x, cueBall->y }, ghostPos, cueBall->id, b.id)) {
                potentialShots++;
                // Bonus for easier shots (closer)
                float dist = GetDistance(cueBall->x, cueBall->y, ghostPos.x, ghostPos.y) + GetDistance(b.x, b.y, aimTargetPos.x, aimTargetPos.y);
                score += std::max(0.0f, 100.0f - dist * 0.1f); // More score for closer shots
            }
        }
    }
    // [+] Advanced Pro Logic: Cluster Analysis
// Evaluate how many balls are currently 'touching' or in tight clusters.
// Winning at Straight Pool requires breaking these clusters open.
    for (size_t i = 0; i < balls.size(); ++i) {
        if (balls[i].id == 0 || balls[i].isPocketed) continue;
        for (size_t j = i + 1; j < balls.size(); ++j) {
            if (balls[j].id == 0 || balls[j].isPocketed) continue;
            float d = GetDistance(balls[i].x, balls[i].y, balls[j].x, balls[j].y);
            if (d < BALL_RADIUS * 3.0f) score -= 30.0f; // Penalty for clusters
        }
    }
    // The AI will now prefer shots that move the cue ball toward these clusters to break them.
    return score;
}

/*// Evaluates a potential shot, calculating its difficulty and the quality of the resulting cue ball position.
AIShotInfo EvaluateShot(Ball* targetBall, int pocketIndex, bool isBank) {
    AIShotInfo shotInfo;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 8);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // --- ROBUST AIMING: Aim deeper into the pocket along the shot line ---
    D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F targetPos = D2D1::Point2F(targetBall->x, targetBall->y);

    // Vector from target ball TO the pocket center
    float shotLineX = pocketPos.x - targetPos.x;
    float shotLineY = pocketPos.y - targetPos.y;
    float len = sqrtf(shotLineX * shotLineX + shotLineY * shotLineY);
    if (len > 1e-6f) {
        shotLineX /= len;
        shotLineY /= len;
    }

    // Aim slightly inside the pocket mouth. This is more reliable than a fixed offset.
    float sweetSpotInset = BALL_RADIUS * 0.75f;
    D2D1_POINT_2F aimTargetPos = {
        pocketPos.x - shotLineX * sweetSpotInset,
        pocketPos.y - shotLineY * sweetSpotInset
    };

    // The ghost ball position required to send the target ball to our smart aim position.
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);

    if (!IsPathClear(D2D1::Point2F(cue->x, cue->y), ghostBallPos, cue->id, targetBall->id)) {
        return shotInfo; // Path is blocked
    }
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) {
        return shotInfo; // Direct shot path to pocket is blocked
    }

    float dx = ghostBallPos.x - cue->x;
    float dy = ghostBallPos.y - cue->y;
    shotInfo.angle = atan2f(dy, dx);

    float cueToGhostDist = GetDistance(cue->x, cue->y, ghostBallPos.x, ghostBallPos.y);
    float targetToPocketDist = GetDistance(targetBall->x, targetBall->y, aimTargetPos.x, aimTargetPos.y);

    shotInfo.power = CalculateShotPower(cueToGhostDist, targetToPocketDist);
    shotInfo.score = 1000.0f - (cueToGhostDist + targetToPocketDist * 1.5f);
    if (isBank) shotInfo.score -= 400.0f; // Penalize difficult bank shots

    // --- Positional Play & Spin Evaluation ---
    float bestLeaveScore = -9999.0f;
    // Try different spins: -1 (draw), 0 (stun), 1 (follow)
    for (int spin_type = -1; spin_type <= 1; ++spin_type) {
        float spinY = spin_type * 0.7f;

        float powerMultiplier = 1.0f;
        if (spin_type == -1) powerMultiplier *= 1.2f;
        else if (spin_type == 1) powerMultiplier *= 1.05f;
        if (isBank) powerMultiplier *= 1.25f; // Banks need more power

        float adjustedPower = std::clamp(shotInfo.power * powerMultiplier, 0.2f, MAX_SHOT_POWER);

        // Predict cue ball end position (simplified model)
        D2D1_POINT_2F cueEndPos;
        float cueTravelDist = targetToPocketDist * 0.5f + adjustedPower * 5.0f;

        if (spin_type == 1) { // Follow
            cueEndPos.x = targetPos.x + cosf(shotInfo.angle) * cueTravelDist * 0.6f;
            cueEndPos.y = targetPos.y + sinf(shotInfo.angle) * cueTravelDist * 0.6f;
        }
        else if (spin_type == -1) { // Draw
            cueEndPos.x = ghostBallPos.x - cosf(shotInfo.angle) * cueTravelDist * 0.4f;
            cueEndPos.y = ghostBallPos.y - sinf(shotInfo.angle) * cueTravelDist * 0.4f;
        }
        else { // Stun
            float perpAngle = shotInfo.angle + PI / 2.0f;
            cueEndPos.x = ghostBallPos.x + cosf(perpAngle) * cueTravelDist * 0.3f;
            cueEndPos.y = ghostBallPos.y + sinf(perpAngle) * cueTravelDist * 0.3f;
        }

        Ball tempCue = *cue;
        tempCue.x = cueEndPos.x;
        tempCue.y = cueEndPos.y;
        float leaveScore = EvaluateTableState(2, &tempCue);

        // Heavily penalize predicted scratches
        for (int p = 0; p < 6; ++p) {
            if (IsBallInPocketBlackArea(tempCue, p)) {
                leaveScore -= 5000.0f;
                break;
            }
        }

        if (leaveScore > bestLeaveScore) {
            bestLeaveScore = leaveScore;
            shotInfo.spinY = spinY;
            shotInfo.spinX = 0;
            shotInfo.predictedCueEndPos = cueEndPos;
            shotInfo.power = adjustedPower; // Use the power for this best-leave scenario
        }
    }

    shotInfo.score += bestLeaveScore; // Add positional score
    shotInfo.possible = true;
    return shotInfo;
}*/

/*// Evaluates a potential shot, calculating its difficulty and the quality of the resulting cue ball position.
AIShotInfo EvaluateShot(Ball* targetBall, int pocketIndex, bool isBank) {
    AIShotInfo shotInfo;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 8);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // --- FOOLPROOF FIX 2: Aim for a "sweet spot" inside the pocket, not the dead center ---
    D2D1_POINT_2F pocketCenter = pocketPositions[pocketIndex];
    D2D1_POINT_2F tableCenter = { TABLE_LEFT + TABLE_WIDTH / 2.0f, TABLE_TOP + TABLE_HEIGHT / 2.0f };

    // Calculate a vector from the table center to the pocket center
    float dirX = pocketCenter.x - tableCenter.x;
    float dirY = pocketCenter.y - tableCenter.y;
    float len = sqrtf(dirX * dirX + dirY * dirY);
    if (len > 1e-6f) {
        dirX /= len;
        dirY /= len;
    }

    // The new target is slightly *inside* the pocket opening, away from the chamfer tips.
    // This makes the AI's shots much more reliable.
    float sweetSpotOffset = BALL_RADIUS * 1.5f; // Aim slightly inside the pocket
    D2D1_POINT_2F aimTargetPos = {
        pocketCenter.x - dirX * sweetSpotOffset,
        pocketCenter.y - dirY * sweetSpotOffset
    };
    // --- END OF TARGETING FIX ---

    //D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F targetPos = D2D1::Point2F(targetBall->x, targetBall->y);
    //D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, pocketIndex);
        // Calculate ghost ball position based on the new, smarter aim target
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);

    // The path from cue to the ghost ball position must be clear.
    if (!IsPathClear(D2D1::Point2F(cue->x, cue->y), ghostBallPos, cue->id, targetBall->id)) {
        return shotInfo; // Path is blocked, invalid shot.
    }

    // For direct shots, the path from the target ball to the pocket must also be clear.
    if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) {
    //if (!isBank && !IsPathClear(targetPos, pocketPos, targetBall->id, -1)) {
        return shotInfo;
    }

    float dx = ghostBallPos.x - cue->x;
    float dy = ghostBallPos.y - cue->y;
    shotInfo.angle = atan2f(dy, dx);

    float cueToGhostDist = GetDistance(cue->x, cue->y, ghostBallPos.x, ghostBallPos.y);
    float targetToPocketDist = GetDistance(targetBall->x, targetBall->y, aimTargetPos.x, aimTargetPos.y);
    //float targetToPocketDist = GetDistance(targetBall->x, targetBall->y, pocketPos.x, pocketPos.y);

    shotInfo.power = CalculateShotPower(cueToGhostDist, targetToPocketDist); // Set a base power
    shotInfo.score = 1000.0f - (cueToGhostDist + targetToPocketDist * 1.5f); // Base score on shot difficulty.
    if (isBank) shotInfo.score -= 250.0f; // Bank shots are harder, so they have a score penalty.


    // --- Positional Play & English (Spin) Evaluation ---
    float bestLeaveScore = -1.0f;
    // Try different spins: -1 (draw/backspin), 0 (stun), 1 (follow/topspin)
    for (int spin_type = -1; spin_type <= 1; ++spin_type) {
        float spinY = spin_type * 0.7f; // Apply vertical spin.

        // Adjust power based on spin type. Draw shots need more power.
        float powerMultiplier = 1.0f;
        if (spin_type == -1) powerMultiplier = 1.2f;  // 20% more power for draw
        else if (spin_type == 1) powerMultiplier = 1.05f; // 5% more power for follow

        float adjustedPower = std::clamp(shotInfo.power * powerMultiplier, 0.2f, MAX_SHOT_POWER);

        // Predict where the cue ball will end up after the shot.
        D2D1_POINT_2F cueEndPos;
        float cueTravelDist = targetToPocketDist * 0.5f + adjustedPower * 5.0f;

        if (spin_type == 1) { // Follow (topspin)
            cueEndPos.x = targetPos.x + cosf(shotInfo.angle) * cueTravelDist * 0.6f;
            cueEndPos.y = targetPos.y + sinf(shotInfo.angle) * cueTravelDist * 0.6f;
        }
        else if (spin_type == -1) { // Draw (backspin)
            cueEndPos.x = ghostBallPos.x - cosf(shotInfo.angle) * cueTravelDist * 0.4f;
            cueEndPos.y = ghostBallPos.y - sinf(shotInfo.angle) * cueTravelDist * 0.4f;
        }
        else { // Stun (no vertical spin) - cue ball deflects
            float perpAngle = shotInfo.angle + PI / 2.0f;
            cueEndPos.x = ghostBallPos.x + cosf(perpAngle) * cueTravelDist * 0.3f;
            cueEndPos.y = ghostBallPos.y + sinf(perpAngle) * cueTravelDist * 0.3f;
        }

        // Create a temporary cue ball at the predicted position to evaluate the leave.
        Ball tempCue = *cue;
        tempCue.x = cueEndPos.x;
        tempCue.y = cueEndPos.y;
        float leaveScore = EvaluateTableState(2, &tempCue);

        // Penalize scratches heavily.
        for (int p = 0; p < 6; ++p) {
            float physicalPocketRadius = ((p == 1 || p == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS) * 1.05f;
            if (GetDistanceSq(cueEndPos.x, cueEndPos.y, pocketPositions[p].x, pocketPositions[p].y) < physicalPocketRadius * physicalPocketRadius * 1.5f) {
                leaveScore -= 5000.0f; // Massive penalty for a predicted scratch.
                break;
            }
        }

        // If this spin results in a better position, store it.
        if (leaveScore > bestLeaveScore) {
            bestLeaveScore = leaveScore;
            shotInfo.spinY = spinY;
            shotInfo.spinX = 0; // Focusing on top/back spin for positional play.
            shotInfo.predictedCueEndPos = cueEndPos;
            shotInfo.power = adjustedPower; // IMPORTANT: Update the shot's power to the adjusted value for this spin
        }
    }

    shotInfo.score += bestLeaveScore * 0.5f; // Add positional score to the shot's total score.
    shotInfo.possible = true;
    return shotInfo;
}*/

/*// --- REPLACED: Top-Level AI Decision Making with Foolproof 8-Ball Logic ---
AIShotInfo AIFindBestShot() {
    AIShotInfo bestShot;
    bestShot.score = -99999.0f;
    bestShot.possible = false;

    Ball* cue = GetCueBall();
    if (!cue) return bestShot;

    const BallType wantType = player2Info.assignedType;
    std::vector<AIShotInfo> possibleShots;

    // --- NEW: Priority-Based Target Selection ---
    // 1. First, identify all legal object balls and a potential 8-ball target separately.
    std::vector<Ball*> legalObjectBalls;
    Ball* eightBallTarget = nullptr;
    const bool on8 = IsPlayerOnEightBall(2);

    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;

        if (b.id == 8) {
            if (on8) {
                eightBallTarget = &b; // The 8-ball is a potential target if the AI has cleared its group.
            }
        }
        else if (wantType == BallType::NONE || b.type == wantType) {
            legalObjectBalls.push_back(&b); // This is a standard object ball for the AI.
        }
    }

    // 2. Create the final list of targets to evaluate based on strict rules.
    std::vector<Ball*> targetsToEvaluate;
    if (!legalObjectBalls.empty()) {
        // **RULE: If there are ANY of the AI's own balls left, it MUST shoot at them.**
        targetsToEvaluate = legalObjectBalls;
    }
    else if (eightBallTarget) {
        // **RULE: Only if NO other balls are left, the AI may shoot at the 8-ball.**
        targetsToEvaluate.push_back(eightBallTarget);
    }
    // --- End Priority-Based Target Selection ---

    // 3. Evaluate direct and bank shots ONLY for the determined legal targets.
    for (Ball* targetBall : targetsToEvaluate) {
        // Evaluate direct shots to all pockets
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot(targetBall, p, false);
            if (cand.possible) {
                possibleShots.push_back(cand);
            }
        }
        // Evaluate bank shots if difficulty is not Easy
        if (aiDifficulty > EASY) {
            AIFindBankShots(targetBall, possibleShots);
        }
    }

    // 4. Select the highest-scoring shot from all valid possibilities.
    if (!possibleShots.empty()) {
        bestShot = possibleShots[0];
        for (const auto& shot : possibleShots) {
            if (shot.score > bestShot.score) {
                bestShot = shot;
            }
        }
    }
    else {
        // 5. If no shots are possible, play the best available safety shot.
        bestShot.possible = true;
        bestShot.score = -99999.0f;
        bestShot.spinX = bestShot.spinY = 0.0f;
        bestShot.pocketIndex = -1;

        std::vector<Ball*> legalSafetyTargets = targetsToEvaluate.empty() ? legalObjectBalls : targetsToEvaluate;

        if (!legalSafetyTargets.empty()) {
            // Safety: Gently hit the easiest-to-reach legal ball towards the center of a rail.
            Ball* safetyTarget = legalSafetyTargets[0];
            float minDistSq = GetDistanceSq(cue->x, cue->y, safetyTarget->x, safetyTarget->y);
            for (size_t i = 1; i < legalSafetyTargets.size(); ++i) {
                float distSq = GetDistanceSq(cue->x, cue->y, legalSafetyTargets[i]->x, legalSafetyTargets[i]->y);
                if (distSq < minDistSq) {
                    minDistSq = distSq;
                    safetyTarget = legalSafetyTargets[i];
                }
            }
            bestShot.targetBall = safetyTarget;
            D2D1_POINT_2F safetyAimPoint = { TABLE_LEFT + TABLE_WIDTH / 2.0f, TABLE_TOP + INNER_RIM_THICKNESS };
            D2D1_POINT_2F ghostPos = CalculateGhostBallPos(safetyTarget, safetyAimPoint);
            bestShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
            bestShot.power = MAX_SHOT_POWER * 0.3f;
        }
        else {
            // Absolute fallback (should never happen): a random soft hit.
            bestShot.angle = (float)(rand() % 314) / 100.0f;
            bestShot.power = MAX_SHOT_POWER * 0.2f;
        }
    }
    return bestShot;
}*/


// NEW
std::vector<AIShotInfo> AIFindAllShots_8Ball() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;

    const BallType wantType = (currentPlayer == 1) ? player1Info.assignedType : player2Info.assignedType;
    const bool on8 = IsPlayerOnEightBall(currentPlayer);
    std::vector<Ball*> legalObjectBalls;
    Ball* eightBallTarget = nullptr;

    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;
        if (b.id == 8) {
            if (on8) eightBallTarget = &b;
        }
        else if (wantType == BallType::NONE || b.type == wantType) {
            legalObjectBalls.push_back(&b);
        }
    }
    //orig
    std::vector<Ball*> targetsToEvaluate;
    if (!legalObjectBalls.empty()) targetsToEvaluate = legalObjectBalls;
    else if (eightBallTarget) targetsToEvaluate.push_back(eightBallTarget);

    //start 8ball fix
        /*// [+] FIX: When the AI is on 8-ball, it MUST target the 8-ball (rules
    // requirement: first contact must be the 8-ball). The previous code
    // used "if (!legalObjectBalls.empty())" as the primary check, which
    // could override the on-8-ball logic if legalObjectBalls was non-empty
    // (e.g., due to a state inconsistency where ballsPocketedCount >= 7
    // but there are still residual group balls on the table — caused by
    // the cheat flow's wrong-player count bug or a race condition). When
    // that happened, the AI would aim at the residual group ball instead
    // of the 8-ball, missing the clear shot on the 8-ball.
    std::vector<Ball*> targetsToEvaluate;
    if (on8 && eightBallTarget) {
        // On 8-ball: ALWAYS target the 8-ball, regardless of residual
        // group balls. This is both the rules requirement and the only
        // way to win the game.
        targetsToEvaluate.push_back(eightBallTarget);
    }
    else if (!legalObjectBalls.empty()) {
        targetsToEvaluate = legalObjectBalls;
    }
    else if (eightBallTarget) {
        targetsToEvaluate.push_back(eightBallTarget);
    }*/
    //end 8ball fix

    // ── PASS 1: strict path clearance ──────────────────────────────────────
    for (Ball* targetBall : targetsToEvaluate) {
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot_8Ball(targetBall, p, false, false);
            if (cand.possible) possibleShots.push_back(cand);
        }
        if (aiDifficulty > EASY) AIFindBankShots(targetBall, possibleShots);
    }

    // ── PASS 2: relaxed path clearance (MEDIUM/HARD only) ──────────────────
    // Fires when nothing at all was found in pass 1. Slightly penalised score.
    if (possibleShots.empty() && aiDifficulty >= MEDIUM) {
        for (Ball* targetBall : targetsToEvaluate) {
            for (int p = 0; p < 6; ++p) {
                AIShotInfo cand = EvaluateShot_8Ball(targetBall, p, false, true);
                if (cand.possible) possibleShots.push_back(cand);
            }
        }
    }

    // ── Combo shots (MEDIUM/HARD) ───────────────────────────────────────────
    if (aiDifficulty > EASY) {
        for (Ball* targetBall : targetsToEvaluate) {
            for (Ball* firstContact : legalObjectBalls) {
                if (firstContact->id == targetBall->id) continue;
                for (int p = 0; p < 6; ++p) {
                    D2D1_POINT_2F aimTargetPos = GetPocketAimTarget(p);
                    D2D1_POINT_2F ghostTarget = CalculateGhostBallPos(targetBall, aimTargetPos);
                    if (!IsPathClear({ targetBall->x, targetBall->y }, aimTargetPos, targetBall->id, -1)) continue;
                    if (!IsPathClear({ firstContact->x, firstContact->y }, ghostTarget, firstContact->id, targetBall->id)) continue;
                    D2D1_POINT_2F ghostFirst = CalculateGhostBallPos(firstContact, ghostTarget);
                    if (!IsPathClear({ cue->x, cue->y }, ghostFirst, cue->id, firstContact->id)) continue;

                    AIShotInfo comboShot;
                    comboShot.possible = true;
                    comboShot.targetBall = firstContact;
                    comboShot.pocketIndex = p;
                    comboShot.isBankShot = false;
                    comboShot.involves8Ball = (targetBall->id == 8);
                    comboShot.angle = atan2f(ghostFirst.y - cue->y, ghostFirst.x - cue->x);
                    float d1 = GetDistance(cue->x, cue->y, ghostFirst.x, ghostFirst.y);
                    float d2 = GetDistance(firstContact->x, firstContact->y, ghostTarget.x, ghostTarget.y);
                    float d3 = GetDistance(targetBall->x, targetBall->y, aimTargetPos.x, aimTargetPos.y);
                    comboShot.power = std::clamp(CalculateShotPower(d1, d2 + d3, false) * 1.3f, 6.0f, MAX_SHOT_POWER);
                    comboShot.score = 250.0f - (d1 + d2 + d3) * 0.5f;
                    if (comboShot.involves8Ball) comboShot.score += 50.0f;
                    comboShot.spinX = 0.0f; comboShot.spinY = 0.0f;
                    possibleShots.push_back(comboShot);
                }
            }
        }
    }

    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    // ── Fallback: cluster break aimed at best reachable pocket ─────────────
    if (possibleShots.empty()) {
        bool clusterFound = false;
        for (Ball* target : targetsToEvaluate) {
            float cX = 0.0f, cY = 0.0f;
            int nearbyBalls = 0;
            for (Ball& other : balls) {
                if (other.id != 0 && !other.isPocketed && other.id != target->id) {
                    if (GetDistanceSq(target->x, target->y, other.x, other.y) < (BALL_RADIUS * 4.5f) * (BALL_RADIUS * 4.5f)) {
                        cX += other.x;
                        cY += other.y;
                        ++nearbyBalls;
                    }
                }
            }
            if (nearbyBalls < 2) continue;

            cX /= nearbyBalls;
            cY /= nearbyBalls;
            D2D1_POINT_2F clusterCenter = { cX, cY };

            // [+] ULTIMATE CLUSTER BREAK FIX: Drive the target ball INTO the cluster's center of mass!
            // By treating the cluster's center as a "pocket", the AI will calculate the exact 
            // cut angle required to smash the target ball deep into the pack for explosive dispersion.
            D2D1_POINT_2F ghostForCluster = CalculateGhostBallPos(target, clusterCenter);
            float aimAtCluster = atan2f(ghostForCluster.y - cue->y, ghostForCluster.x - cue->x);

            float hitDistSq = 0.0f;
            // Raycast ensures we hit our target first to avoid the foul!
            Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, aimAtCluster, hitDistSq);

            float finalAim;
            if (hitB && hitB->id == target->id) {
                finalAim = aimAtCluster;
            }
            else {
                // Fallback: If cutting into the cluster causes a foul (path blocked by an opponent's ball), 
                // hit our ball dead-center, but use heavy TOPSPIN so the cue ball plows forward into the pack!
                float headOnAim = atan2f(target->y - cue->y, target->x - cue->x);
                hitB = FindFirstHitBall({ cue->x, cue->y }, headOnAim, hitDistSq);
                if (hitB && hitB->id == target->id) {
                    finalAim = headOnAim;
                }
                else {
                    continue; // Completely blocked, try next target
                }
            }

            AIShotInfo clusterShot;
            clusterShot.possible = true;
            clusterShot.targetBall = target;
            clusterShot.pocketIndex = -1; // Not aiming for a pocket
            clusterShot.spinX = 0.0f;
            clusterShot.spinY = 0.5f; // Heavy Topspin (Follow) ensures forward momentum into the pack
            clusterShot.angle = finalAim;
            clusterShot.power = MAX_SHOT_POWER;
            clusterShot.score = 150.0f;
            possibleShots.push_back(clusterShot);
            clusterFound = true;
            break;
        }

        // ── Safety: gentle legal hit to avoid a foul ───────────────────────
        if (!clusterFound) {
            AIShotInfo safetyShot;
            safetyShot.possible = true;
            safetyShot.score = -99999.0f;
            safetyShot.spinX = 0.0f;
            // [+] FIX: CPU Opponent Foul Bug — heavy topspin/follow keeps cue ball rolling to rail
            safetyShot.spinY = 0.5f;
            safetyShot.pocketIndex = -1;

            // ── BUG FIX: Raycast to every legal target and pick the CLOSEST
            //    one whose path is actually clear (i.e. the first ball the
            //    ray hits IS our target).  The old code picked by raw distance
            //    only, so an opponent's ball sitting between the cue and the
            //    target would be struck first — an instant foul.  This was a
            //    major contributor to the "snowball fouls" pattern.
            Ball* bestTarget = nullptr;
            float  bestDistSq = 1e10f;
            for (Ball* t : targetsToEvaluate) {
                float angleToT = atan2f(t->y - cue->y, t->x - cue->x);
                float hitDistSq = 0.0f;
                Ball* firstHit = FindFirstHitBall({ cue->x, cue->y },
                    angleToT, hitDistSq);
                if (firstHit && firstHit->id == t->id &&
                    hitDistSq < bestDistSq) {
                    bestDistSq = hitDistSq;
                    bestTarget = t;
                }
            }

            if (bestTarget) {
                // Clear path confirmed — aim at the target.
                float baseAngle = atan2f(bestTarget->y - cue->y,
                    bestTarget->x - cue->x);
                float nudge = (aiDifficulty == HARD) ? 0.04f : 0.08f;
                D2D1_POINT_2F nudgedGhost = {
                    bestTarget->x - cosf(baseAngle + nudge) * (BALL_RADIUS * 2.0f),
                    bestTarget->y - sinf(baseAngle + nudge) * (BALL_RADIUS * 2.0f)
                };
                safetyShot.targetBall = bestTarget;

                float ghostAngle = atan2f(nudgedGhost.y - cue->y,
                    nudgedGhost.x - cue->x);
                float angleDelta = fabsf(ghostAngle - baseAngle);
                if (angleDelta > PI) angleDelta = 2.0f * PI - angleDelta;
                safetyShot.angle = (angleDelta < (PI * 0.05f))
                    ? ghostAngle : baseAngle;

                // [+] FIX: CPU Opponent Foul Bug — dynamic power based on distance to nearest rail
                float distCueToTarget = GetDistance(cue->x, cue->y, bestTarget->x, bestTarget->y);
                float distTargetToRail = GetDistanceToNearestRail(bestTarget->x, bestTarget->y);
                safetyShot.power = CalculateShotPower(distCueToTarget, distTargetToRail, false);
            }
            else {
                // No clear path to ANY legal ball.  Fall back to the closest
                // legal ball by raw distance (even if blocked) — a blocked
                // shot may still hit the right ball via deflection, which is
                // strictly better than shooting randomly.
                Ball* closestLegal = nullptr;
                float closestDistSq = 1e10f;
                for (Ball* t : targetsToEvaluate) {
                    float dSq = GetDistanceSq(cue->x, cue->y, t->x, t->y);
                    if (dSq < closestDistSq) {
                        closestDistSq = dSq;
                        closestLegal = t;
                    }
                }
                if (closestLegal) {
                    safetyShot.targetBall = closestLegal;

                    // [+] BUG FIX: If completely snookered, attempt a rudimentary 1-rail kick 
                    // shot to avoid plowing straight into the blocking ball and guaranteeing a foul.
                    bool kickFound = false;
                    D2D1_POINT_2F rails[4] = {
                        {cue->x, TABLE_TOP + INNER_RIM_THICKNESS},
                        {cue->x, TABLE_BOTTOM - INNER_RIM_THICKNESS},
                        {TABLE_LEFT + INNER_RIM_THICKNESS, cue->y},
                        {TABLE_RIGHT - INNER_RIM_THICKNESS, cue->y}
                    };
                    for (int i = 0; i < 4; ++i) {
                        D2D1_POINT_2F vTarget = { closestLegal->x, closestLegal->y };
                        if (i == 0) vTarget.y = rails[i].y - (closestLegal->y - rails[i].y);
                        else if (i == 1) vTarget.y = rails[i].y + (rails[i].y - closestLegal->y);
                        else if (i == 2) vTarget.x = rails[i].x - (closestLegal->x - rails[i].x);
                        else if (i == 3) vTarget.x = rails[i].x + (rails[i].x - closestLegal->x);

                        float kickAngle = atan2f(vTarget.y - cue->y, vTarget.x - cue->x);
                        float hitDistSq = 0.0f;
                        Ball* firstHit = FindFirstHitBall({ cue->x, cue->y }, kickAngle, hitDistSq);

                        // If the kick angle hits no obstructing ball before the rail, use it!
                        if (!firstHit || hitDistSq > GetDistanceSq(cue->x, cue->y, rails[i].x, rails[i].y)) {
                            safetyShot.angle = kickAngle;
                            safetyShot.power = MAX_SHOT_POWER * 0.65f;
                            kickFound = true;
                            break;
                        }
                    }

                    if (!kickFound) {
                        safetyShot.angle = atan2f(closestLegal->y - cue->y, closestLegal->x - cue->x);
                        float distCueToTarget = GetDistance(cue->x, cue->y, closestLegal->x, closestLegal->y);
                        float distTargetToRail = GetDistanceToNearestRail(closestLegal->x, closestLegal->y);
                        safetyShot.power = CalculateShotPower(distCueToTarget, distTargetToRail, false);
                    }
                }
                else {
                    // [+] FIX: No legal ball exists anywhere on the table
                    safetyShot.angle = (float)(rand() % 314) / 100.0f;
                    safetyShot.power = MAX_SHOT_POWER;
                    safetyShot.targetBall = nullptr;
                }
            }
            possibleShots.push_back(safetyShot);
        }
    }
    return possibleShots;
}

// --- REPLACED: Top-Level AI Decision Making with Foolproof 8-Ball & Safety Logic (v2) ---
// --- RENAME existing AIFindBestShot to AIFindBestShot_8Ball ---
// ==================== 8-BALL AI ====================
/*std::vector<AIShotInfo> AIFindAllShots_8Ball() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;

    const BallType wantType = (currentPlayer == 1) ? player1Info.assignedType : player2Info.assignedType;
    const bool on8 = IsPlayerOnEightBall(currentPlayer);
    std::vector<Ball*> legalObjectBalls;
    Ball* eightBallTarget = nullptr;

    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;
        if (b.id == 8) {
            if (on8) eightBallTarget = &b;
        }
        else if (wantType == BallType::NONE || b.type == wantType) {
            legalObjectBalls.push_back(&b);
        }
    }

    std::vector<Ball*> targetsToEvaluate;
    if (!legalObjectBalls.empty()) targetsToEvaluate = legalObjectBalls;
    else if (eightBallTarget) targetsToEvaluate.push_back(eightBallTarget);

    for (Ball* targetBall : targetsToEvaluate) {
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot_8Ball(targetBall, p, false);
            if (cand.possible) {
                D2D1_POINT_2F ghostPos = CalculateGhostBallPos(targetBall, pocketPositions[p]);
                float cutAmountSq = GetDistanceSq(ghostPos.x, ghostPos.y, targetBall->x, targetBall->y);
                if (cutAmountSq > (BALL_RADIUS * 1.9f) * (BALL_RADIUS * 1.9f)) cand.score += 50.0f;
                possibleShots.push_back(cand);
            }
        }
        if (aiDifficulty > EASY) AIFindBankShots(targetBall, possibleShots);
    }

    // --- NEW: AI Combo Shots Logic (8-Ball) ---
    if (aiDifficulty > EASY) {
        for (Ball* targetBall : targetsToEvaluate) { // The ball to sink
            for (Ball* firstContact : legalObjectBalls) { // The ball to hit first
                if (firstContact->id == targetBall->id) continue;
                for (int p = 0; p < 6; ++p) {
                    D2D1_POINT_2F aimTargetPos = GetPocketAimTarget(p);
                    D2D1_POINT_2F ghostTarget = CalculateGhostBallPos(targetBall, aimTargetPos);

                    if (!IsPathClear({ targetBall->x, targetBall->y }, aimTargetPos, targetBall->id, -1)) continue;
                    if (!IsPathClear({ firstContact->x, firstContact->y }, ghostTarget, firstContact->id, targetBall->id)) continue;

                    D2D1_POINT_2F ghostFirst = CalculateGhostBallPos(firstContact, ghostTarget);
                    if (!IsPathClear({ cue->x, cue->y }, ghostFirst, cue->id, firstContact->id)) continue;

                    AIShotInfo comboShot;
                    comboShot.possible = true;
                    comboShot.targetBall = firstContact;
                    comboShot.pocketIndex = p;
                    comboShot.isBankShot = false;
                    comboShot.involves8Ball = (targetBall->id == 8);
                    comboShot.angle = atan2f(ghostFirst.y - cue->y, ghostFirst.x - cue->x);

                    float d1 = GetDistance(cue->x, cue->y, ghostFirst.x, ghostFirst.y);
                    float d2 = GetDistance(firstContact->x, firstContact->y, ghostTarget.x, ghostTarget.y);
                    float d3 = GetDistance(targetBall->x, targetBall->y, aimTargetPos.x, aimTargetPos.y);
                    comboShot.power = std::clamp(CalculateShotPower(d1, d2 + d3, false) * 1.3f, 6.0f, MAX_SHOT_POWER);

                    // NERFED: Lowered from 800 to 250 so direct shots take priority
                    comboShot.score = 250.0f - (d1 + d2 + d3) * 0.5f; // Lower base score for difficulty
                    if (comboShot.involves8Ball) comboShot.score += 50.0f; // Smaller 8-ball bonus
                    comboShot.spinX = 0; comboShot.spinY = 0.0f;
                    possibleShots.push_back(comboShot);
                }
            }
        }
    }

    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    if (possibleShots.empty()) {
        // --- NEW: AI Cluster Breaking Logic (8-Ball) ---
        bool clusterFound = false;
        for (Ball* target : targetsToEvaluate) {
            int nearbyBalls = 0;
            for (Ball& other : balls) {
                if (other.id != 0 && !other.isPocketed && other.id != target->id) {
                    if (GetDistanceSq(target->x, target->y, other.x, other.y) < (BALL_RADIUS * 4.0f) * (BALL_RADIUS * 4.0f)) {
                        nearbyBalls++;
                    }
                }
            }
            if (nearbyBalls >= 2) { // Target is in a cluster
                float aimAngle = atan2f(target->y - cue->y, target->x - cue->x);
                float hitDistSq = 0.0f;
                Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, aimAngle, hitDistSq);

                // FIX: Use raycast instead of IsPathClear to ignore balls behind the target
                if (hitB && hitB->id == target->id) {
                    AIShotInfo clusterShot;
                    clusterShot.possible = true;
                    clusterShot.targetBall = target;
                    clusterShot.pocketIndex = -1;
                    clusterShot.angle = atan2f(target->y - cue->y, target->x - cue->x);
                    clusterShot.power = MAX_SHOT_POWER; // BLAAAST
                    clusterShot.spinY = -0.5f; // Draw spin for control
                    clusterShot.spinX = 0.0f;
                    // NERFED: Lowered from 500 to 150 so it's a fallback, not a priority
                    clusterShot.score = 150.0f; // Heavily favored over basic safety
                    possibleShots.push_back(clusterShot);
                    clusterFound = true;
                    break;
                }
            }
        }

        if (!clusterFound) {
            AIShotInfo safetyShot;
            safetyShot.possible = true;
            safetyShot.score = -99999.0f;
            safetyShot.spinX = safetyShot.spinY = 0.0f;
            safetyShot.pocketIndex = -1;

            Ball* bestSafetyTarget = nullptr;
            float minAngleToHit = 1000.0f;
            std::vector<Ball*> legalSafetyTargets = targetsToEvaluate.empty() ? legalObjectBalls : targetsToEvaluate;

            for (Ball* target : legalSafetyTargets) {
                D2D1_POINT_2F ghostPos = { target->x, target->y };
                if (IsPathClear({ cue->x, cue->y }, ghostPos, cue->id, target->id)) {
                    float angleToBall = atan2f(target->y - cue->y, target->x - cue->x);
                    float angleDiff = fabsf(angleToBall - cueAngle);
                    if (angleDiff < minAngleToHit) {
                        minAngleToHit = angleDiff;
                        bestSafetyTarget = target;
                    }
                }
            }

            if (bestSafetyTarget) {
                float angleToTarget = atan2f(bestSafetyTarget->y - cue->y, bestSafetyTarget->x - cue->x);
                D2D1_POINT_2F ghostPos = {
                    bestSafetyTarget->x - cosf(angleToTarget + 0.1f) * (BALL_RADIUS * 2.0f),
                    bestSafetyTarget->y - sinf(angleToTarget + 0.1f) * (BALL_RADIUS * 2.0f)
                };
                safetyShot.targetBall = bestSafetyTarget;
                safetyShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
                safetyShot.power = MAX_SHOT_POWER * 0.2f;
            }
            else {
                safetyShot.angle = (float)(rand() % 314) / 100.0f;
                safetyShot.power = MAX_SHOT_POWER * 0.2f;
            }
            possibleShots.push_back(safetyShot);
        }
    }
    return possibleShots;
}*/

AIShotInfo AIFindBestShot_8Ball() {
    return AIFindAllShots_8Ball().front();
}


std::vector<AIShotInfo> AIFindAllShots_StraightPool() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;

    bool isClusterScenario = (ballsOnTableCount >= 10);

    // ── PASS 1: strict path clearance ─────────────────────────────────────
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot_StraightPool(&b, p, false, false);
            if (cand.possible) {
                if (isClusterScenario) {
                    float distToRack = GetDistance(b.x, b.y, RACK_POS_X, RACK_POS_Y);
                    if (distToRack < BALL_RADIUS * 6.0f) {
                        cand.power = MAX_SHOT_POWER;
                        cand.score += 2000.0f;
                    }
                }
                possibleShots.push_back(cand);
            }
        }
    }

    // ── PASS 2: relaxed path clearance (MEDIUM/HARD only) ─────────────────
    if (possibleShots.empty() && aiDifficulty >= MEDIUM) {
        for (Ball& b : balls) {
            if (b.isPocketed || b.id == 0) continue;
            for (int p = 0; p < 6; ++p) {
                AIShotInfo cand = EvaluateShot_StraightPool(&b, p, false, true);
                if (cand.possible) {
                    if (isClusterScenario) {
                        float distToRack = GetDistance(b.x, b.y, RACK_POS_X, RACK_POS_Y);
                        if (distToRack < BALL_RADIUS * 6.0f) {
                            cand.power = MAX_SHOT_POWER;
                            cand.score += 2000.0f;
                        }
                    }
                    possibleShots.push_back(cand);
                }
            }
        }
    }

    // ── Bank shots ─────────────────────────────────────────────────────────
    if (aiDifficulty > EASY) {
        for (Ball& b : balls) {
            if (b.isPocketed || b.id == 0) continue;
            AIFindBankShots(&b, possibleShots);
        }
    }

    // ── Combo shots ────────────────────────────────────────────────────────
    if (aiDifficulty > EASY) {
        for (Ball& targetBall : balls) {
            if (targetBall.isPocketed || targetBall.id == 0) continue;
            for (Ball& firstContact : balls) {
                if (firstContact.isPocketed || firstContact.id == 0 || firstContact.id == targetBall.id) continue;
                for (int p = 0; p < 6; ++p) {
                    D2D1_POINT_2F aimTargetPos = GetPocketAimTarget(p);
                    D2D1_POINT_2F ghostTarget = CalculateGhostBallPos(&targetBall, aimTargetPos);
                    if (!IsPathClear({ targetBall.x, targetBall.y }, aimTargetPos, targetBall.id, -1))          continue;
                    if (!IsPathClear({ firstContact.x, firstContact.y }, ghostTarget, firstContact.id, targetBall.id)) continue;
                    D2D1_POINT_2F ghostFirst = CalculateGhostBallPos(&firstContact, ghostTarget);
                    if (!IsPathClear({ cue->x, cue->y }, ghostFirst, cue->id, firstContact.id))                continue;

                    AIShotInfo comboShot;
                    comboShot.possible = true;
                    comboShot.targetBall = &firstContact;
                    comboShot.pocketIndex = p;
                    comboShot.isBankShot = false;
                    comboShot.angle = atan2f(ghostFirst.y - cue->y, ghostFirst.x - cue->x);
                    float d1 = GetDistance(cue->x, cue->y, ghostFirst.x, ghostFirst.y);
                    float d2 = GetDistance(firstContact.x, firstContact.y, ghostTarget.x, ghostTarget.y);
                    float d3 = GetDistance(targetBall.x, targetBall.y, aimTargetPos.x, aimTargetPos.y);
                    comboShot.power = std::clamp(CalculateShotPower(d1, d2 + d3, false) * 1.3f, 6.0f, MAX_SHOT_POWER);
                    comboShot.score = 250.0f - (d1 + d2 + d3) * 0.5f;
                    if (isClusterScenario) comboShot.score += 50.0f;
                    comboShot.spinX = 0.0f;
                    comboShot.spinY = 0.0f;
                    possibleShots.push_back(comboShot);
                }
            }
        }
    }

    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    // ── Fallback: cluster break aimed at best reachable pocket ─────────────
    if (possibleShots.empty()) {
        bool clusterFound = false;

        for (Ball& target : balls) {
            if (target.id == 0 || target.isPocketed) continue;
            float cX = 0.0f, cY = 0.0f;
            int nearbyBalls = 0;
            for (Ball& other : balls) {
                if (other.id != 0 && !other.isPocketed && other.id != target.id) {
                    if (GetDistanceSq(target.x, target.y, other.x, other.y) < (BALL_RADIUS * 4.5f) * (BALL_RADIUS * 4.5f)) {
                        cX += other.x;
                        cY += other.y;
                        ++nearbyBalls;
                    }
                }
            }
            if (nearbyBalls < 2) continue;

            cX /= nearbyBalls;
            cY /= nearbyBalls;
            D2D1_POINT_2F clusterCenter = { cX, cY };

            // [+] ULTIMATE CLUSTER BREAK FIX: Drive target into Center of Mass
            D2D1_POINT_2F ghostForCluster = CalculateGhostBallPos(&target, clusterCenter);
            float aimAtCluster = atan2f(ghostForCluster.y - cue->y, ghostForCluster.x - cue->x);

            float hitDistSq = 0.0f;
            Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, aimAtCluster, hitDistSq);

            float finalAim;
            if (hitB && hitB->id == target.id) {
                finalAim = aimAtCluster;
            }
            else {
                // Fallback head-on with Topspin
                float headOnAim = atan2f(target.y - cue->y, target.x - cue->x);
                hitB = FindFirstHitBall({ cue->x, cue->y }, headOnAim, hitDistSq);
                if (hitB && hitB->id == target.id) {
                    finalAim = headOnAim;
                }
                else {
                    continue;
                }
            }

            AIShotInfo clusterShot;
            clusterShot.possible = true;
            clusterShot.targetBall = &target;
            clusterShot.pocketIndex = -1;
            clusterShot.spinX = 0.0f;
            clusterShot.spinY = 0.5f; // Heavy Topspin
            clusterShot.angle = finalAim;
            clusterShot.power = MAX_SHOT_POWER;
            clusterShot.score = 150.0f;
            possibleShots.push_back(clusterShot);
            clusterFound = true;
            break;
        }

        // ── Safety ─────────────────────────────────────────────────────────
        if (!clusterFound) {
            AIShotInfo safetyShot;
            safetyShot.possible = true;
            safetyShot.score = -99999.0f;
            safetyShot.spinX = 0.0f;
            // [+] FIX: CPU Opponent Foul Bug — heavy topspin/follow keeps cue ball rolling
            safetyShot.spinY = 0.5f;
            safetyShot.pocketIndex = -1;

            Ball* bestTarget = nullptr;
            float  bestDistSq = 1e10f;
            // [+] FIX: Straight Pool Wrong-Ball-First Foul — raycast to every ball
            // on the table and only accept one as bestTarget if it is genuinely
            // the FIRST ball the cue ball's path would strike.
            for (Ball& b : balls) {
                if (b.isPocketed || b.id == 0) continue;
                float angleToB = atan2f(b.y - cue->y, b.x - cue->x);
                float hitDistSq = 0.0f;
                Ball* firstHit = FindFirstHitBall({ cue->x, cue->y }, angleToB, hitDistSq);
                if (firstHit && firstHit->id == b.id && hitDistSq < bestDistSq) {
                    bestDistSq = hitDistSq;
                    bestTarget = &b;
                }
            }
            if (bestTarget) {
                // Clear path confirmed — aim at the target.
                float baseAngle = atan2f(bestTarget->y - cue->y, bestTarget->x - cue->x);
                float nudge = (aiDifficulty == HARD) ? 0.04f : 0.08f;
                D2D1_POINT_2F nudgedGhost = {
                    bestTarget->x - cosf(baseAngle + nudge) * (BALL_RADIUS * 2.0f),
                    bestTarget->y - sinf(baseAngle + nudge) * (BALL_RADIUS * 2.0f)
                };
                safetyShot.targetBall = bestTarget;

                float ghostAngle = atan2f(nudgedGhost.y - cue->y, nudgedGhost.x - cue->x);
                float angleDelta = fabsf(ghostAngle - baseAngle);
                if (angleDelta > PI) angleDelta = 2.0f * PI - angleDelta;
                safetyShot.angle = (angleDelta < (PI * 0.05f)) ? ghostAngle : baseAngle;

                // [+] FIX: CPU Opponent Foul Bug — power now scales with how far
                // the target ball must travel to reach a cushion
                float distCueToTarget = GetDistance(cue->x, cue->y, bestTarget->x, bestTarget->y);
                float distTargetToRail = GetDistanceToNearestRail(bestTarget->x, bestTarget->y);
                safetyShot.power = CalculateShotPower(distCueToTarget, distTargetToRail, false);
            }
            else {
                // [+] FIX: No clear path to ANY ball. Fall back to the closest
                // ball by raw distance.
                Ball* closestLegal = nullptr;
                float closestDistSq = 1e10f;
                for (Ball& b : balls) {
                    if (b.isPocketed || b.id == 0) continue;
                    float dSq = GetDistanceSq(cue->x, cue->y, b.x, b.y);
                    if (dSq < closestDistSq) { closestDistSq = dSq; closestLegal = &b; }
                }
                if (closestLegal) {
                    safetyShot.targetBall = closestLegal;
                    safetyShot.angle = atan2f(closestLegal->y - cue->y, closestLegal->x - cue->x);
                    float distCueToTarget = GetDistance(cue->x, cue->y, closestLegal->x, closestLegal->y);
                    float distTargetToRail = GetDistanceToNearestRail(closestLegal->x, closestLegal->y);
                    safetyShot.power = CalculateShotPower(distCueToTarget, distTargetToRail, false);
                }
                else {
                    // [+] FIX: No ball at all on the table to reference
                    safetyShot.angle = (float)(rand() % 314) / 100.0f;
                    safetyShot.power = MAX_SHOT_POWER;
                    safetyShot.targetBall = nullptr;
                }
            }
            possibleShots.push_back(safetyShot);
        }
    }
    return possibleShots;
}

// [Location: Replace existing AIFindBestShot_StraightPool function]
// --- REPLACED: Straight Pool AI with Rack-Breaking Logic ---
// ==================== STRAIGHT POOL AI ====================
/*std::vector<AIShotInfo> AIFindAllShots_StraightPool() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;

    bool isClusterScenario = (ballsOnTableCount >= 10);

    // 1. Evaluate Direct Shots
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot_StraightPool(&b, p, false);
            if (cand.possible) {
                if (isClusterScenario) {
                    float distToRack = GetDistance(b.x, b.y, RACK_POS_X, RACK_POS_Y);
                    if (distToRack < BALL_RADIUS * 6.0f) {
                        cand.power = MAX_SHOT_POWER;
                        cand.score += 2000.0f;
                    }
                }
                possibleShots.push_back(cand);
            }
        }
    }

    // 2. Evaluate Combo Shots (Straight Pool)
    // --- NEW: AI Combo Shots Logic (Straight Pool) ---
    if (aiDifficulty > EASY) {
        for (Ball& targetBall : balls) {
            if (targetBall.isPocketed || targetBall.id == 0) continue;
            for (Ball& firstContact : balls) {
                if (firstContact.isPocketed || firstContact.id == 0 || firstContact.id == targetBall.id) continue;

                for (int p = 0; p < 6; ++p) {
                    D2D1_POINT_2F aimTargetPos = GetPocketAimTarget(p);
                    D2D1_POINT_2F ghostTarget = CalculateGhostBallPos(&targetBall, aimTargetPos);

                    if (!IsPathClear({targetBall.x, targetBall.y}, aimTargetPos, targetBall.id, -1)) continue;
                    if (!IsPathClear({firstContact.x, firstContact.y}, ghostTarget, firstContact.id, targetBall.id)) continue;

                    D2D1_POINT_2F ghostFirst = CalculateGhostBallPos(&firstContact, ghostTarget);
                    if (!IsPathClear({cue->x, cue->y}, ghostFirst, cue->id, firstContact.id)) continue;

                    AIShotInfo comboShot;
                    comboShot.possible = true;
                    comboShot.targetBall = &firstContact;
                    comboShot.pocketIndex = p;
                    comboShot.isBankShot = false;
                    comboShot.angle = atan2f(ghostFirst.y - cue->y, ghostFirst.x - cue->x);

                    float d1 = GetDistance(cue->x, cue->y, ghostFirst.x, ghostFirst.y);
                    float d2 = GetDistance(firstContact.x, firstContact.y, ghostTarget.x, ghostTarget.y);
                    float d3 = GetDistance(targetBall.x, targetBall.y, aimTargetPos.x, aimTargetPos.y);
                    comboShot.power = std::clamp(CalculateShotPower(d1, d2 + d3, false) * 1.3f, 6.0f, MAX_SHOT_POWER);

                    // NERFED: Lowered from 800 to 250
                    comboShot.score = 250.0f - (d1 + d2 + d3) * 0.5f;
                    if (isClusterScenario) comboShot.score += 50.0f; // Nerfed from +1500 // High priority if clustered
                    comboShot.spinX = 0; comboShot.spinY = 0;
                    possibleShots.push_back(comboShot);
                }
            }
        }
    }

    // 3. Sort Shots by Score
    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    // 4. Fallback: Cluster Breaking & Safety Logic
    if (possibleShots.empty()) {
        bool clusterFound = false;

        // Try to find a cluster to smash
        for (Ball& target : balls) {
            if (target.id == 0 || target.isPocketed) continue;

            int nearbyBalls = 0;
            for (Ball& other : balls) {
                if (other.id != 0 && !other.isPocketed && other.id != target.id) {
                    if (GetDistanceSq(target.x, target.y, other.x, other.y) < (BALL_RADIUS * 4.0f) * (BALL_RADIUS * 4.0f)) {
                        nearbyBalls++;
                    }
                }
            }

            if (nearbyBalls >= 2) { // Target is in a cluster
                float aimAngle = atan2f(target.y - cue->y, target.x - cue->x);
                float hitDistSq = 0.0f;
                Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, aimAngle, hitDistSq);

                // FIX: Use raycast instead of IsPathClear to ignore balls behind the target
                if (hitB && hitB->id == target.id) {
                    AIShotInfo clusterShot;
                    clusterShot.possible = true;
                    clusterShot.targetBall = &target;
                    clusterShot.pocketIndex = -1;
                    clusterShot.angle = atan2f(target.y - cue->y, target.x - cue->x);
                    clusterShot.power = MAX_SHOT_POWER; // BLAAAST
                    clusterShot.spinY = -0.5f; // Draw spin for cue ball control
                    clusterShot.spinX = 0.0f;
                    // NERFED: Lowered from 500 to 150
                    clusterShot.score = 150.0f; // Heavily favored over basic safety
                    possibleShots.push_back(clusterShot);
                    clusterFound = true;
                    break;
                }
            }
        }

        // If no cluster to smash, execute standard safety
        if (!clusterFound) {
            AIShotInfo safetyShot;
            safetyShot.possible = true;
            safetyShot.score = -99999.0f;
            safetyShot.spinX = 0; safetyShot.spinY = 0; safetyShot.pocketIndex = -1;

            Ball* easiestTarget = nullptr;
            float minHitDistSq = 1e10f;
            for (Ball& b : balls) {
                if (b.isPocketed || b.id == 0) continue;
                if (IsPathClear({ cue->x, cue->y }, { b.x, b.y }, cue->id, b.id)) {
                    float distSq = GetDistanceSq(cue->x, cue->y, b.x, b.y);
                    if (distSq < minHitDistSq) {
                        minHitDistSq = distSq;
                        easiestTarget = &b;
                    }
                }
            }
            if (easiestTarget) {
                float angleToTarget = atan2f(easiestTarget->y - cue->y, easiestTarget->x - cue->x);
                D2D1_POINT_2F ghostPos = {
                    easiestTarget->x - cosf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f,
                    easiestTarget->y - sinf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f
                };
                safetyShot.targetBall = easiestTarget;
                safetyShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
                safetyShot.power = MAX_SHOT_POWER * 0.2f;
            }
            else {
                safetyShot.angle = (float)(rand() % 314) / 100.0f;
                safetyShot.power = MAX_SHOT_POWER * 0.2f;
                safetyShot.targetBall = nullptr;
            }
            possibleShots.push_back(safetyShot);
        }
    }
    return possibleShots;
}*/

AIShotInfo AIFindBestShot_StraightPool() {
    return AIFindAllShots_StraightPool().front();
}

// uncomment below 6-2-2026 latest gemini fixes for AI amend current below vv
/*// --- NEW AI Strategy Function for Straight Pool ---
AIShotInfo AIFindBestShot_StraightPool() {
    AIShotInfo bestShot;
    bestShot.score = -99999.0f; bestShot.possible = false;
    Ball* cue = GetCueBall();
    if (!cue) return bestShot;

    std::vector<AIShotInfo> possibleShots;

    // Target Selection: Any numbered ball (1-15) on the table
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue; // Skip cue and pocketed balls

        // Evaluate direct shots to all pockets for this ball
        for (int p = 0; p < 6; ++p) {
            // Use a modified EvaluateShot for Straight Pool scoring
            AIShotInfo cand = EvaluateShot_StraightPool(&b, p, false);
            if (cand.possible) {
                possibleShots.push_back(cand);
            }
        }
        // Evaluate bank shots (optional, maybe only for higher difficulty?)
        if (aiDifficulty > EASY) {
            // Need AIFindBankShots_StraightPool or adapt existing one
            // For now, let's skip banks to simplify
        }
    }

    // Select the best shot
    if (!possibleShots.empty()) {
        bestShot = possibleShots[0];
        for (const auto& shot : possibleShots) {
            if (shot.score > bestShot.score) {
                bestShot = shot;
            }
        }
    }
    else {
        // Safety Shot Logic (Simplified: hit easiest ball softly)
        bestShot.possible = true; // Mark as possible (safety is always possible)
        bestShot.score = -99999.0f; // Very low score
        bestShot.spinX = 0; bestShot.spinY = 0; bestShot.pocketIndex = -1;

        Ball* easiestTarget = nullptr;
        float minHitDistSq = 1e10f;

        for (Ball& b : balls) {
            if (b.isPocketed || b.id == 0) continue;
            // Simplified ghost pos = ball center for safety check
            if (IsPathClear({ cue->x, cue->y }, { b.x, b.y }, cue->id, b.id)) {
                float distSq = GetDistanceSq(cue->x, cue->y, b.x, b.y);
                if (distSq < minHitDistSq) {
                    minHitDistSq = distSq;
                    easiestTarget = &b;
                }
            }
        }

        if (easiestTarget) {
            // Aim slightly off-center to just tap it
            float angleToTarget = atan2f(easiestTarget->y - cue->y, easiestTarget->x - cue->x);
            D2D1_POINT_2F ghostPos = {
                easiestTarget->x - cosf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f,
                easiestTarget->y - sinf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f
            };
            bestShot.targetBall = easiestTarget;
            bestShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
            bestShot.power = MAX_SHOT_POWER * 0.2f; // Soft tap
        }
        else {
            // Absolute fallback (hit randomly, softly)
            bestShot.angle = (float)(rand() % 314) / 100.0f;
            bestShot.power = MAX_SHOT_POWER * 0.2f;
            bestShot.targetBall = nullptr; // No specific target
        }
    }
    return bestShot;
}*/

// --- NEW: 9-Ball Table State Evaluation (for positional leave) ---
float EvaluateTableState_NineBall(Ball* cueBall) {
    if (!cueBall) return 0.0f;
    float score = 0.0f;

    // Find what the *next* lowest ball on the table would be
    int nextLowestBall = -1;
    for (int id = lowestBallOnTable + 1; id <= 9; ++id) {
        Ball* b = GetBallById(id);
        if (b && !b->isPocketed) {
            nextLowestBall = id;
            break;
        }
    }

    if (nextLowestBall == -1) { // No other balls left, must be on the 9-ball
        nextLowestBall = 9;
    }

    Ball* nextTarget = GetBallById(nextLowestBall);
    if (!nextTarget) return 0.0f; // Should not happen

    // Score is based on how easy it is to shoot the *next* target
    for (int p = 0; p < 6; ++p) {
        D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(p, nextTarget, cueBall);
        D2D1_POINT_2F ghostPos = CalculateGhostBallPos(nextTarget, aimTargetPos);
        if (IsPathClear({ cueBall->x, cueBall->y }, ghostPos, cueBall->id, nextTarget->id)) {
            float dist = GetDistance(cueBall->x, cueBall->y, ghostPos.x, ghostPos.y) + GetDistance(nextTarget->x, nextTarget->y, aimTargetPos.x, aimTargetPos.y);
            score += std::max(0.0f, 200.0f - dist * 0.2f); // High bonus for an easy next shot
        }
    }
    return score;
}


AIShotInfo EvaluateShot_NineBall(Ball* targetBall, int pocketIndex, bool isBank, bool isCombo, bool relaxedPath /*= false*/) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 9);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    const float pathMult = relaxedPath ? 1.72f : 2.02f;

    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    if (isCombo) {
        if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1, pathMult)) return shotInfo;
    }
    else {
        if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id, pathMult)) return shotInfo;
        if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1, pathMult))     return shotInfo;
    }

    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);
    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    float maxCutAngle = (aiDifficulty == EASY) ? (PI * 0.40f) :
        (aiDifficulty == MEDIUM) ? (PI * 0.44f) : (PI * 0.47f);
    float minCutScore = (aiDifficulty == EASY) ? 0.18f :
        (aiDifficulty == MEDIUM) ? 0.12f : 0.07f;

    if (cutAngle > maxCutAngle) return shotInfo;
    float cutScore = std::max(0.0f, 1.0f - cutAngle / maxCutAngle);
    if (cutScore < minCutScore) return shotInfo;

    float distancePenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distancePenalty;
    if (relaxedPath)                          shotInfo.score -= 80.0f;
    if (isBank)                               shotInfo.score -= 500.0f;
    if (isCombo)                              shotInfo.score += 500.0f;
    if (targetBall->id == lowestBallOnTable)  shotInfo.score += 1000.0f;
    if (targetBall->id == 9)                  shotInfo.score += 10000.0f;

    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);
    shotInfo.spinX = 0.0f;
    shotInfo.spinY = 0.0f;
    shotInfo.possible = true;
    return shotInfo;
}

// --- NEW: 9-Ball Shot Evaluation (similar to Straight Pool but simpler leave eval) ---
// --- NEW: 9-Ball Shot Evaluation (UPGRADED with 8-Ball Aiming Logic and Positional TODO) ---
/*AIShotInfo EvaluateShot_NineBall(Ball* targetBall, int pocketIndex, bool isBank, bool isCombo) {
    AIShotInfo shotInfo;
    shotInfo.possible = false;
    shotInfo.targetBall = targetBall;
    shotInfo.pocketIndex = pocketIndex;
    shotInfo.isBankShot = isBank;
    shotInfo.involves8Ball = (targetBall && targetBall->id == 9);

    Ball* cue = GetCueBall();
    if (!cue || !targetBall) return shotInfo;

    // 1. Core Industry Algorithm: Pure Ghost Ball Calculation
    D2D1_POINT_2F pocketPos = pocketPositions[pocketIndex];
    D2D1_POINT_2F aimTargetPos = ComputeAdaptiveAimTarget(pocketIndex, targetBall, cue);
    D2D1_POINT_2F targetPos = { targetBall->x, targetBall->y };

    // Ghost Ball center is exactly 2.0 radii away from target center on the aim line
    D2D1_POINT_2F ghostBallPos = CalculateGhostBallPos(targetBall, aimTargetPos);
    shotInfo.ghostBallPos = ghostBallPos;

    // 2. Physics-Informed Path Checks
    if (isCombo) {
        // For a combo, we only check the object ball's path to the pocket
        if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) return shotInfo;
    }
    else {
        // For a direct shot, check Cue to Ghost and Target to Pocket
        if (!IsPathClear({ cue->x, cue->y }, ghostBallPos, cue->id, targetBall->id)) return shotInfo;
        if (!isBank && !IsPathClear(targetPos, aimTargetPos, targetBall->id, -1)) return shotInfo;
    }

    // 3. Cut-Angle Feasibility Analysis (Professional EV Scoring)
    D2D1_POINT_2F vCue = { ghostBallPos.x - cue->x, ghostBallPos.y - cue->y };
    D2D1_POINT_2F vObj = { aimTargetPos.x - targetBall->x, aimTargetPos.y - targetBall->y };

    float magCue = sqrtf(vCue.x * vCue.x + vCue.y * vCue.y);
    float magObj = sqrtf(vObj.x * vObj.x + vObj.y * vObj.y);

    if (magCue < 1e-4f || magObj < 1e-4f) return shotInfo;

    // Note: When isCombo is true, magCue is the distance from the Lowest Ball (acting as cue) to the Ghost Ball
    float dot = (vCue.x * vObj.x + vCue.y * vObj.y) / (magCue * magObj);
    float cutAngle = acosf(std::clamp(dot, -1.0f, 1.0f));

    if (cutAngle > (PI * 0.45f)) return shotInfo;

    float cutScore = std::max(0.0f, 1.0f - cutAngle / (PI * 0.45f));

    // Pruning: Ignore shots that are physically improbable (extremely thin cuts)
    if (cutScore < 0.15f) return shotInfo;

    // 4. Final Heuristic Scoring
    float distPenalty = (magCue * 0.015f) + (magObj * 0.01f);
    shotInfo.score = (cutScore * 400.0f) - distPenalty;

    // Apply adjustments for 9-Ball strategy
    if (isBank) shotInfo.score -= 500.0f;
    if (isCombo) shotInfo.score += 500.0f; // Combos are high-value
    if (targetBall->id == lowestBallOnTable) shotInfo.score += 1000.0f; // Must hit this ball
    if (targetBall->id == 9) shotInfo.score += 10000.0f; // Max priority for the win

    // 5. Shot Parameter Generation
    shotInfo.angle = atan2f(ghostBallPos.y - cue->y, ghostBallPos.x - cue->x);
    shotInfo.power = CalculateShotPower(magCue, magObj, isBank);

    // --- NEW: Rudimentary English Spin Logic ---
    if (!isBank && !isCombo && cutAngle < PI * 0.15f) {
        shotInfo.spinY = -0.65f; // Draw (backspin) for straight shots
        shotInfo.power = std::clamp(shotInfo.power * 1.15f, 0.0f, MAX_SHOT_POWER);
    }
    else if (!isBank && !isCombo && cutAngle >= PI * 0.15f && cutAngle < PI * 0.35f) {
        shotInfo.spinY = 0.45f;  // Follow (topspin)
        shotInfo.spinX = 0.0f;
    }
    else {
        shotInfo.spinX = 0.0f;
        shotInfo.spinY = 0.0f;
    }

    shotInfo.possible = true;
    return shotInfo;
}*/


std::vector<AIShotInfo> AIFindAllShots_NineBall() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;

    Ball* targetBall = GetBallById(lowestBallOnTable);
    if (!targetBall) return possibleShots;

    // Push-out logic
    bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);
    if (isPushOutAvailable && isAITurn && !g_hintActive) {
        bool canSeeTarget = IsPathClear({ cue->x, cue->y }, { targetBall->x, targetBall->y }, cue->id, targetBall->id);
        bool hasGoodShot = false;
        if (canSeeTarget) {
            for (int p = 0; p < 6; ++p) {
                AIShotInfo cand = EvaluateShot_NineBall(targetBall, p, false, false, false);
                if (cand.possible && cand.score > 500.0f) { hasGoodShot = true; break; }
            }
        }
        isPushOutAvailable = false;
        if (!hasGoodShot) {
            isPushOutShot = true;
            AIShotInfo pushOutShot;
            pushOutShot.possible = true;
            pushOutShot.score = 0;
            pushOutShot.angle = atan2f((TABLE_TOP + TABLE_HEIGHT / 2.0f) - cue->y,
                (TABLE_LEFT + TABLE_WIDTH / 2.0f) - cue->x);
            pushOutShot.power = MAX_SHOT_POWER * 0.2f;
            possibleShots.push_back(pushOutShot);
            return possibleShots;
        }
    }

    // ── PASS 1: strict direct shots at lowest ball ─────────────────────────
    for (int p = 0; p < 6; ++p) {
        AIShotInfo cand = EvaluateShot_NineBall(targetBall, p, false, false, false);
        if (cand.possible) possibleShots.push_back(cand);
    }

    // ── PASS 2: relaxed path clearance (MEDIUM/HARD only) ─────────────────
    if (possibleShots.empty() && aiDifficulty >= MEDIUM) {
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot_NineBall(targetBall, p, false, false, true);
            if (cand.possible) possibleShots.push_back(cand);
        }
    }

    // ── Combo shots: cue -> intermediate -> lowest ball -> pocket ──────────
    for (Ball& intermediate : balls) {
        if (intermediate.isPocketed || intermediate.id == 0 || intermediate.id == targetBall->id) continue;
        for (int p = 0; p < 6; ++p) {
            AIShotInfo comboCand = EvaluateShot_NineBall(&intermediate, p, false, true, false);
            if (!comboCand.possible) continue;

            if (!IsPathClear({ targetBall->x, targetBall->y }, comboCand.ghostBallPos, targetBall->id, intermediate.id)) continue;
            D2D1_POINT_2F finalGhostForCue = CalculateGhostBallPos(targetBall, comboCand.ghostBallPos);
            if (!IsPathClear({ cue->x, cue->y }, finalGhostForCue, cue->id, targetBall->id)) continue;

            comboCand.angle = atan2f(finalGhostForCue.y - cue->y, finalGhostForCue.x - cue->x);
            float totalDist = GetDistance(cue->x, cue->y, finalGhostForCue.x, finalGhostForCue.y)
                + GetDistance(targetBall->x, targetBall->y, comboCand.ghostBallPos.x, comboCand.ghostBallPos.y);
            comboCand.score -= totalDist * 0.5f;
            possibleShots.push_back(comboCand);
        }
    }

    // ── Bank shots ─────────────────────────────────────────────────────────
    if (aiDifficulty > EASY) {
        AIFindBankShots(targetBall, possibleShots);
    }

    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    // ── Fallback: cluster break aimed at best reachable pocket ─────────────
    if (possibleShots.empty()) {
        float cX = 0.0f, cY = 0.0f;
        int nearbyBalls = 0;
        for (Ball& other : balls) {
            if (other.id != 0 && !other.isPocketed && other.id != targetBall->id) {
                if (GetDistanceSq(targetBall->x, targetBall->y, other.x, other.y) < (BALL_RADIUS * 4.5f) * (BALL_RADIUS * 4.5f)) {
                    cX += other.x;
                    cY += other.y;
                    ++nearbyBalls;
                }
            }
        }

        float finalAim;
        bool canSmash = false;

        if (nearbyBalls >= 1) { // Even 1 ball nearby is enough to try to smash into it
            cX /= nearbyBalls;
            cY /= nearbyBalls;
            D2D1_POINT_2F clusterCenter = { cX, cY };

            // [+] ULTIMATE CLUSTER BREAK FIX: Drive target into Center of Mass
            D2D1_POINT_2F ghostForCluster = CalculateGhostBallPos(targetBall, clusterCenter);
            float aimAtCluster = atan2f(ghostForCluster.y - cue->y, ghostForCluster.x - cue->x);

            float hitDistSq = 0.0f;
            Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, aimAtCluster, hitDistSq);
            if (hitB && hitB->id == targetBall->id) {
                finalAim = aimAtCluster;
                canSmash = true;
            }
        }

        if (!canSmash) {
            // Fallback head-on with Topspin
            float headOnAim = atan2f(targetBall->y - cue->y, targetBall->x - cue->x);
            float hitDistSq = 0.0f;
            Ball* hitB = FindFirstHitBall({ cue->x, cue->y }, headOnAim, hitDistSq);
            if (hitB && hitB->id == targetBall->id) {
                finalAim = headOnAim;
                canSmash = true;
            }
        }

        if (canSmash) {
            AIShotInfo clusterShot;
            clusterShot.possible = true;
            clusterShot.targetBall = targetBall;
            clusterShot.pocketIndex = -1;
            clusterShot.spinX = 0.0f;
            clusterShot.spinY = 0.5f; // Heavy topspin
            clusterShot.angle = finalAim;
            clusterShot.power = MAX_SHOT_POWER;
            clusterShot.score = 150.0f;
            possibleShots.push_back(clusterShot);
        }
        else {
            // ── Safety ─────────────────────────────────────────────────────
            AIShotInfo safetyShot;
            safetyShot.possible = true;
            safetyShot.score = -99999.0f;
            safetyShot.spinX = 0.0f;
            // [+] FIX: CPU Opponent Foul Bug — heavy topspin/follow
            safetyShot.spinY = 0.5f;
            safetyShot.pocketIndex = -1;
            safetyShot.targetBall = targetBall;

            // [+] BUG FIX: If completely snookered in 9-Ball, attempt a 1-rail kick 
            // shot instead of blasting directly into the obstructing ball.
            bool kickFound = false;
            D2D1_POINT_2F rails[4] = {
                {cue->x, TABLE_TOP + INNER_RIM_THICKNESS},
                {cue->x, TABLE_BOTTOM - INNER_RIM_THICKNESS},
                {TABLE_LEFT + INNER_RIM_THICKNESS, cue->y},
                {TABLE_RIGHT - INNER_RIM_THICKNESS, cue->y}
            };
            for (int i = 0; i < 4; ++i) {
                D2D1_POINT_2F vTarget = { targetBall->x, targetBall->y };
                if (i == 0) vTarget.y = rails[i].y - (targetBall->y - rails[i].y);
                else if (i == 1) vTarget.y = rails[i].y + (rails[i].y - targetBall->y);
                else if (i == 2) vTarget.x = rails[i].x - (targetBall->x - rails[i].x);
                else if (i == 3) vTarget.x = rails[i].x + (rails[i].x - targetBall->x);

                float kickAngle = atan2f(vTarget.y - cue->y, vTarget.x - cue->x);
                float hitDistSq = 0.0f;
                Ball* firstHit = FindFirstHitBall({ cue->x, cue->y }, kickAngle, hitDistSq);

                if (!firstHit || hitDistSq > GetDistanceSq(cue->x, cue->y, rails[i].x, rails[i].y)) {
                    safetyShot.angle = kickAngle;
                    safetyShot.power = MAX_SHOT_POWER * 0.65f;
                    kickFound = true;
                    break;
                }
            }

            if (!kickFound) {
                // If kicks fail, fall back to direct aim (inevitable foul but handles edge cases)
                float baseAngle = atan2f(targetBall->y - cue->y, targetBall->x - cue->x);
                float nudge = (aiDifficulty == HARD) ? 0.04f : 0.08f;
                D2D1_POINT_2F nudgedGhost = {
                    targetBall->x - cosf(baseAngle + nudge) * (BALL_RADIUS * 2.0f),
                    targetBall->y - sinf(baseAngle + nudge) * (BALL_RADIUS * 2.0f)
                };
                float ghostAngle = atan2f(nudgedGhost.y - cue->y, nudgedGhost.x - cue->x);
                float angleDelta = fabsf(ghostAngle - baseAngle);
                if (angleDelta > PI) angleDelta = 2.0f * PI - angleDelta;
                safetyShot.angle = (angleDelta < (PI * 0.05f)) ? ghostAngle : baseAngle;

                // [+] FIX: Dynamic safety power based on distance to nearest rail
                float distCueToTarget = GetDistance(cue->x, cue->y, targetBall->x, targetBall->y);
                float distTargetToRail = GetDistanceToNearestRail(targetBall->x, targetBall->y);
                safetyShot.power = CalculateShotPower(distCueToTarget, distTargetToRail, false);
            }

            possibleShots.push_back(safetyShot);
        }
    }
    return possibleShots;
}

// --- NEW: 9-Ball AI Top-Level Decision (with Push-Out Tweak) ---
// ==================== 9-BALL AI ====================
/*std::vector<AIShotInfo> AIFindAllShots_NineBall() {
    std::vector<AIShotInfo> possibleShots;
    Ball* cue = GetCueBall();
    if (!cue) return possibleShots;
    Ball* targetBall = GetBallById(lowestBallOnTable);
    if (!targetBall) return possibleShots;

    // AI Pushout logic (Only if it's the AI's actual turn, ignore if we're just calculating hints)
    bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);
    if (isPushOutAvailable && isAITurn && !g_hintActive) {
        bool canSeeTarget = IsPathClear({ cue->x, cue->y }, { targetBall->x, targetBall->y }, cue->id, targetBall->id);
        bool hasGoodShot = false;
        if (canSeeTarget) {
            for (int p = 0; p < 6; ++p) {
                AIShotInfo cand = EvaluateShot_NineBall(targetBall, p, false, false);
                if (cand.possible && cand.score > 500.0f) {
                    hasGoodShot = true; break;
                }
            }
        }
        if (hasGoodShot) { isPushOutAvailable = false; }
        else {
            isPushOutAvailable = false;
            isPushOutShot = true;
            AIShotInfo pushOutShot;
            pushOutShot.possible = true;
            pushOutShot.score = 0;
            pushOutShot.angle = atan2f((TABLE_TOP + TABLE_HEIGHT / 2.0f) - cue->y, (TABLE_LEFT + TABLE_WIDTH / 2.0f) - cue->x);
            pushOutShot.power = MAX_SHOT_POWER * 0.2f;
            possibleShots.push_back(pushOutShot);
            return possibleShots;
        }
    }

    for (int p = 0; p < 6; ++p) {
        AIShotInfo cand = EvaluateShot_NineBall(targetBall, p, false, false);
        if (cand.possible) possibleShots.push_back(cand);
    }

    for (Ball& intermediate : balls) {
        if (intermediate.isPocketed || intermediate.id == 0 || intermediate.id == targetBall->id) continue;
        for (int p = 0; p < 6; ++p) {
            AIShotInfo comboCand = EvaluateShot_NineBall(&intermediate, p, false, true);
            if (comboCand.possible) {
                if (IsPathClear({ targetBall->x, targetBall->y }, comboCand.ghostBallPos, targetBall->id, intermediate.id)) {
                    D2D1_POINT_2F finalGhostForCue = CalculateGhostBallPos(targetBall, comboCand.ghostBallPos);
                    if (IsPathClear({ cue->x, cue->y }, finalGhostForCue, cue->id, targetBall->id)) {
                        comboCand.angle = atan2f(finalGhostForCue.y - cue->y, finalGhostForCue.x - cue->x);

                        // NERFED: Remove the wild +1000.0f bonus.
                        // Instead, penalize combos based on distance so direct shots stay king,
                        // UNLESS this combo sinks the 9-ball for a win.
                        float totalDist = GetDistance(cue->x, cue->y, finalGhostForCue.x, finalGhostForCue.y) +
                            GetDistance(targetBall->x, targetBall->y, comboCand.ghostBallPos.x, comboCand.ghostBallPos.y);

                        comboCand.score -= (totalDist * 0.5f); // Apply difficulty penalty

                        possibleShots.push_back(comboCand);
                    }
                }
            }
        }
    }

    if (aiDifficulty > EASY) AIFindBankShots(targetBall, possibleShots);

    std::sort(possibleShots.begin(), possibleShots.end(), [](const AIShotInfo& a, const AIShotInfo& b) {
        return a.score > b.score;
        });

    if (possibleShots.empty()) {
        AIShotInfo safetyShot;
        safetyShot.possible = true;
        safetyShot.score = -99999.0f;
        safetyShot.spinX = 0; safetyShot.spinY = 0; safetyShot.pocketIndex = -1;
        float angleToTarget = atan2f(targetBall->y - cue->y, targetBall->x - cue->x);
        D2D1_POINT_2F ghostPos = {
            targetBall->x - cosf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f,
            targetBall->y - sinf(angleToTarget + 0.1f) * BALL_RADIUS * 2.0f
        };
        safetyShot.targetBall = targetBall;
        safetyShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
        safetyShot.power = MAX_SHOT_POWER * 0.2f;
        possibleShots.push_back(safetyShot);
    }
    return possibleShots;
}*/

AIShotInfo AIFindBestShot_NineBall() {
    return AIFindAllShots_NineBall().front();
}

//[00000]
/*// --- REPLACED: Top-Level AI Decision Making ---
AIShotInfo AIFindBestShot() {
    AIShotInfo bestShot;
    bestShot.score = -99999.0f;
    bestShot.possible = false;

    Ball* cue = GetCueBall();
    if (!cue) return bestShot;

    const bool on8 = IsPlayerOnEightBall(2);
    const BallType wantType = player2Info.assignedType;
    std::vector<AIShotInfo> possibleShots;

    // 1. Find all legal balls the AI can target.
    std::vector<Ball*> legalTargets;
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;
        bool isLegalTarget = on8 ? (b.id == 8) : (wantType == BallType::NONE || b.type == wantType);
        if (isLegalTarget) {
            legalTargets.push_back(&b);
        }
    }

    // 2. Evaluate direct and bank shots for all legal targets.
    for (Ball* targetBall : legalTargets) {
        // Evaluate direct shots to all pockets
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot(targetBall, p, false);
            if (cand.possible) {
                possibleShots.push_back(cand);
            }
        }

        // Evaluate bank shots if difficulty is not Easy
        if (aiDifficulty > EASY) {
            AIFindBankShots(targetBall, possibleShots);
        }
    }

    // 3. Select the highest-scoring shot from all possibilities.
    if (!possibleShots.empty()) {
        bestShot = possibleShots[0];
        for (const auto& shot : possibleShots) {
            if (shot.score > bestShot.score) {
                bestShot = shot;
            }
        }
    }
    else {
        // 4. If no shots are possible, play the best available safety.
        bestShot.possible = true;
        bestShot.score = -99999.0f;
        bestShot.spinX = bestShot.spinY = 0.0f;
        bestShot.pocketIndex = -1;

        if (!legalTargets.empty()) {
            // Safety: Gently hit the easiest-to-reach legal ball towards the center of a rail.
            Ball* safetyTarget = legalTargets[0];
            float minDist = GetDistanceSq(cue->x, cue->y, safetyTarget->x, safetyTarget->y);
            for (size_t i = 1; i < legalTargets.size(); ++i) {
                float dist = GetDistanceSq(cue->x, cue->y, legalTargets[i]->x, legalTargets[i]->y);
                if (dist < minDist) {
                    minDist = dist;
                    safetyTarget = legalTargets[i];
                }
            }

            bestShot.targetBall = safetyTarget;
            D2D1_POINT_2F safetyAimPoint = { TABLE_LEFT + TABLE_WIDTH / 2.0f, TABLE_TOP + INNER_RIM_THICKNESS };
            D2D1_POINT_2F ghostPos = CalculateGhostBallPos(safetyTarget, safetyAimPoint);
            bestShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
            bestShot.power = MAX_SHOT_POWER * 0.3f; // Soft safety tap
        }
        else {
            // Absolute fallback (should never happen): a random soft hit.
            bestShot.angle = (float)(rand() % 314) / 100.0f;
            bestShot.power = MAX_SHOT_POWER * 0.2f;
        }
    }
    return bestShot;
}*/

/*// High-level planner that decides which shot to take.
AIShotInfo AIFindBestShot() {
    AIShotInfo bestShot;
    bestShot.score = -99999.0f; // Initialize with a very low score
    bestShot.possible = false;

    Ball* cue = GetCueBall();
    if (!cue) return bestShot;

    const bool on8 = IsPlayerOnEightBall(2);
    const BallType wantType = player2Info.assignedType;
    std::vector<AIShotInfo> possibleShots;

    // 1. Evaluate all possible direct and bank shots on legal targets.
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;

        bool isLegalTarget = on8 ? (b.id == 8) : (wantType == BallType::NONE || b.type == wantType);
        if (!isLegalTarget) continue;

        // A. Evaluate direct shots to all pockets
        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot(&b, p, false); // false = not a bank shot
            if (cand.possible) {
                possibleShots.push_back(cand);
            }
        }

        // B. Evaluate bank shots if difficulty is not Easy
        if (aiDifficulty > EASY) {
            AIFindBankShots(&b, possibleShots);
        }
    }

    // 2. Find the best shot from the list of possibilities.
    if (!possibleShots.empty()) {
        bestShot = possibleShots[0];
        for (size_t i = 1; i < possibleShots.size(); ++i) {
            if (possibleShots[i].score > bestShot.score) {
                bestShot = possibleShots[i];
            }
        }
    }
    else {
        // 3. If no makeable shots, play a defensive "safety" shot.
        bestShot.possible = true;
        bestShot.score = -99999.0f;
        bestShot.spinX = bestShot.spinY = 0.0f;
        bestShot.pocketIndex = -1;
        bestShot.targetBall = nullptr;

        Ball* legalSafetyTarget = nullptr;
        for (Ball& b : balls) {
            if (b.isPocketed || b.id == 0) continue;
            bool isLegalTarget = on8 ? (b.id == 8) : (wantType == BallType::NONE || b.type == wantType);
            if (isLegalTarget) { legalSafetyTarget = &b; break; }
        }

        if (legalSafetyTarget) {
            // Smart safety: Hit the legal ball softly toward a rail, away from pockets.
            float dx = legalSafetyTarget->x - (TABLE_LEFT + TABLE_WIDTH / 2.0f);
            float dy = legalSafetyTarget->y - (TABLE_TOP + TABLE_HEIGHT / 2.0f);
            float angleToCenter = atan2f(dy, dx);

            // Aim to hit the ball on the side, perpendicular to the line to the center
            float hitAngle = angleToCenter + PI / 2.0f;

            D2D1_POINT_2F ghostPos = {
                legalSafetyTarget->x - cosf(hitAngle) * BALL_RADIUS * 2.0f,
                legalSafetyTarget->y - sinf(hitAngle) * BALL_RADIUS * 2.0f
            };

            bestShot.angle = atan2f(ghostPos.y - cue->y, ghostPos.x - cue->x);
            bestShot.power = MAX_SHOT_POWER * 0.25f; // A soft tap
        }
        else {
            // Fallback safety (should be rare): hit in a random safe-ish direction
            bestShot.angle = static_cast<float>(rand()) / RAND_MAX * PI; // Aim towards top half
            bestShot.power = MAX_SHOT_POWER * 0.2f;
        }
    }

    return bestShot;
}*/

// High-level planner that decides which shot to take.
/*AIShotInfo AIFindBestShot() {
    AIShotInfo bestShot;
    bestShot.possible = false;

    Ball* cue = GetCueBall();
    if (!cue) return bestShot;

    const bool on8 = IsPlayerOnEightBall(2);
    const BallType wantType = player2Info.assignedType;
    std::vector<AIShotInfo> possibleShots;

    // 1. Evaluate all possible direct shots on legal targets.
    for (Ball& b : balls) {
        if (b.isPocketed || b.id == 0) continue;

        bool isLegalTarget = on8 ? (b.id == 8) : (wantType == BallType::NONE || b.type == wantType);
        if (!isLegalTarget) continue;

        for (int p = 0; p < 6; ++p) {
            AIShotInfo cand = EvaluateShot(&b, p, false); // false = not a bank shot
            if (cand.possible) {
                possibleShots.push_back(cand);
            }
        }
    }

    // TODO: Add evaluation for bank shots here if desired.

    // 2. Find the best shot from the list of possibilities.
    if (!possibleShots.empty()) {
        bestShot = possibleShots[0];
        for (size_t i = 1; i < possibleShots.size(); ++i) {
            if (possibleShots[i].score > bestShot.score) {
                bestShot = possibleShots[i];
            }
        }
    }
    else {
        // 3. If no makeable shots are found, play a defensive "safety" shot.
        // This involves hitting a legal ball softly to a safe location.
        bestShot.possible = true;
        bestShot.angle = static_cast<float>(rand()) / RAND_MAX * 2.0f * PI;
        bestShot.power = MAX_SHOT_POWER * 0.25f; // A soft safety hit.
        bestShot.spinX = bestShot.spinY = 0.0f;
        bestShot.targetBall = nullptr;
        bestShot.score = -99999.0f; // Safety is a last resort.
        bestShot.pocketIndex = -1;
    }

    return bestShot;
}*/

// The top-level function that orchestrates the AI's turn.
void AIMakeDecision() {
    aiPlannedShotDetails.isValid = false;
    Ball* cueBall = GetCueBall();
    bool isAITurn = g_isDemoMode || (isPlayer2AI && currentPlayer == 2);
    if (!cueBall || !isAITurn) return;

    AIShotInfo bestShot;
    // --- Branch AI strategy based on Game Type ---
    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        bestShot = AIFindBestShot_8Ball(); // Use existing 8-ball logic (potentially rename func)
    }
    else if (currentGameType == GameType::NINE_BALL) {
        bestShot = AIFindBestShot_NineBall(); // Use new 9-ball logic
    }
    else { // STRAIGHT_POOL
        bestShot = AIFindBestShot_StraightPool(); // Call new Straight Pool logic
    }

    if (bestShot.possible) {
        // Call pocket only needed in 8-Ball
        if (currentGameType == GameType::EIGHT_BALL_MODE && bestShot.involves8Ball) { // 8-ball is ID 8
            if (currentPlayer == 1) calledPocketP1 = bestShot.pocketIndex;
            else calledPocketP2 = bestShot.pocketIndex;
        }
        else {
            if (currentPlayer == 1) calledPocketP1 = -1;
            else calledPocketP2 = -1;
        }

        // Load the chosen shot parameters into the game state.
        aiPlannedShotDetails.angle = bestShot.angle;
        aiPlannedShotDetails.power = bestShot.power;
        aiPlannedShotDetails.spinX = bestShot.spinX;
        aiPlannedShotDetails.spinY = bestShot.spinY;
        aiPlannedShotDetails.isValid = true;

        // Set global aiming variables for visualization
        // Use high-precision vector injection to ensure zero drift
        cueAngle = aiPlannedShotDetails.angle;
        shotPower = aiPlannedShotDetails.power;
        cueSpinX = aiPlannedShotDetails.spinX;
        cueSpinY = aiPlannedShotDetails.spinY;
        aiIsDisplayingAim = true;
        aiAimDisplayFramesLeft = AI_AIM_DISPLAY_DURATION_FRAMES;

    }
    else {
        // No valid shot found (rare, fallback to safety handled within FindBestShot funcs)
         // If FindBestShot returned possible=false (absolute failure), switch turns
        aiPlannedShotDetails.isValid = false;
        SwitchTurns(); // Concede turn if no shot or safety is possible
    }
}

// --- END: ENHANCED AI LOGIC ---



//  Estimate the power that will carry the cue-ball to the ghost position
//  *and* push the object-ball the remaining distance to the pocket.
//
//  • cueToGhostDist    – pixels from cue to ghost-ball centre
//  • targetToPocketDist– pixels from object-ball to chosen pocket
//
//  The function is fully deterministic (good for AI search) yet produces
//  human-looking power levels.
//


// --- REPLACED: Highly Accurate Ghost Ball Calculation ---
// Calculates the precise point of contact (ghost ball center) for any given shot.
D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F targetPos) {
    if (!targetBall) return { 0, 0 };

    // Calculate the vector from the target ball to the aim target
    float dx = targetPos.x - targetBall->x;
    float dy = targetPos.y - targetBall->y;
    float len = sqrtf(dx * dx + dy * dy);

    // Safety check to prevent division by zero
    if (len < 1e-4f) return { targetBall->x, targetBall->y };

    // Calculate Ghost Ball Position
    // The ghost ball must be exactly 2.0 radii away from the target ball 
    // along the aim line, positioned BEHIND the target ball.
    return {
        targetBall->x - (dx / len) * (BALL_RADIUS * 2.0f),
        targetBall->y - (dy / len) * (BALL_RADIUS * 2.0f)
    };
}

// ------------------------------------------------------------------
//  Return the ghost-ball centre needed for the target ball to roll
//  straight into the chosen pocket.
// ------------------------------------------------------------------
// --- REPLACED: Highly Accurate Ghost Ball Calculation ---
// Calculates the precise point of contact (ghost ball center) for any given shot.
/*D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F pocketPos) {
    if (!targetBall) return { 0, 0 };
    D2D1_POINT_2F targetCenter = { targetBall->x, targetBall->y };

    // Vector from target to pocket
    float dx = pocketPos.x - targetCenter.x;
    float dy = pocketPos.y - targetCenter.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 1e-6f) return targetCenter;

    // Professional Pivot: Aim 1.2x radius deep to ensure the ball clears the "horn" of the chamfer
    float pocketInset = BALL_RADIUS * 1.2f;
    float targetX = pocketPos.x + (dx / dist) * pocketInset;
    float targetY = pocketPos.y + (dy / dist) * pocketInset;

    // Recalculate direction to the new 'deep' target
    dx = targetX - targetCenter.x;
    dy = targetY - targetCenter.y;
    dist = sqrtf(dx * dx + dy * dy);

    // The ghost ball is exactly 2.0 radii away on the line of centers
    return { targetCenter.x - (dx / dist) * (BALL_RADIUS * 2.0f),
             targetCenter.y - (dy / dist) * (BALL_RADIUS * 2.0f) };
}*/
// uncomment below 6-2-2026 latest gemini fixes for AI amend current below vv
/*D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F pocketPos) {
    if (!targetBall) return { 0, 0 };

    // Industry Standard Ghost Ball Algorithm:
    // The ghost ball center is exactly 2.0 radii away from the target ball's center,
    // aligned perfectly with the line connecting the pocket center to the target center.
    float dx = targetBall->x - pocketPos.x;
    float dy = targetBall->y - pocketPos.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1e-4f) return { targetBall->x, targetBall->y };

    return {
        targetBall->x + (dx / len) * BALL_RADIUS * 2.0f,
        targetBall->y + (dy / len) * BALL_RADIUS * 2.0f
    };
}*/

/*D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F pocketPos)
{
    if (!targetBall) return D2D1::Point2F(0, 0);

    float vx = pocketPos.x - targetBall->x;
    float vy = pocketPos.y - targetBall->y;
    float L = sqrtf(vx * vx + vy * vy);
    if (L < 1.0f) L = 1.0f;                // safety
    vx /= L;   vy /= L;

    // compute pocket visual radius from the nearest pocket position (if you have pocket index available prefer that)
    // But since this function receives pocketPos, we will pick a conservative inset factor consistent with GhostPos.
    const float ghostOffset = BALL_RADIUS * 2.2f;

    return D2D1::Point2F(
        targetBall->x - vx * ghostOffset,
        targetBall->y - vy * ghostOffset);
}*/

/*D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F pocketPos)
//D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, int pocketIndex)
{
    if (!targetBall) return D2D1::Point2F(0, 0);

    //D2D1_POINT_2F P = pocketPositions[pocketIndex];

    float vx = pocketPos.x - targetBall->x;
    float vy = pocketPos.y - targetBall->y;
    //float vx = P.x - targetBall->x;
    //float vy = P.y - targetBall->y;
    float L = sqrtf(vx * vx + vy * vy);
    if (L < 1.0f) L = 1.0f;                // safety

    vx /= L;   vy /= L;

    return D2D1::Point2F(
        targetBall->x - vx * (BALL_RADIUS * 2.0f),
        targetBall->y - vy * (BALL_RADIUS * 2.0f));
}*/

// Calculate the position the cue ball needs to hit for the target ball to go towards the pocket
// ────────────────────────────────────────────────────────────────
//   2.  Shot evaluation & search
// ────────────────────────────────────────────────────────────────

/*//  Calculate ghost-ball position so that cue hits target towards pocket (disable 19/3/26 7PM)
static inline D2D1_POINT_2F GhostPos(const Ball* tgt, int pocketIdx)
{
    // Compute an aiming ghost that references the pocket *opening* not merely the pocket center.
    // This pushes the ghost slightly deeper so AI doesn't graze chamfer tips.
    D2D1_POINT_2F P = pocketPositions[pocketIdx];
    float vx = P.x - tgt->x;
    float vy = P.y - tgt->y;
    float L = sqrtf(vx * vx + vy * vy);
    if (L < 1e-6f) L = 1.0f;
    vx /= L;  vy /= L;

    // Determine pocket visual radius (middle pockets are larger)
    float pocketR = (pocketIdx == 1 || pocketIdx == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
    // Aim a bit inside the pocket opening (a fraction of the pocket radius) so shots go into the mouth.
    const float pocketInsetFactor = 0.55f; // 0..1, how deep from pocket center we consider the "opening center"
    D2D1_POINT_2F pocketEdge = D2D1::Point2F(P.x - vx * (pocketR * pocketInsetFactor), P.y - vy * (pocketR * pocketInsetFactor));

    // Ghost offset: distance behind the target ball where the cue ball should contact it.
    // Make this slightly larger than 2*BALL_RADIUS to avoid grazing the chamfer.
    const float ghostOffset = BALL_RADIUS * 2.2f;

    // Return the ghost position relative to the target ball along the direction to the pocketEdge
    return D2D1::Point2F(tgt->x - vx * ghostOffset, tgt->y - vy * ghostOffset);
}*/

/*static inline D2D1_POINT_2F GhostPos(const Ball* tgt, int pocketIdx)
{
    D2D1_POINT_2F P = pocketPositions[pocketIdx];
    float vx = P.x - tgt->x;
    float vy = P.y - tgt->y;
    float L = sqrtf(vx * vx + vy * vy);
    vx /= L;  vy /= L;
    return D2D1::Point2F(tgt->x - vx * (BALL_RADIUS * 2.0f),
        tgt->y - vy * (BALL_RADIUS * 2.0f));
}*/

/*//  Heuristic: shorter + straighter + proper group = higher score (disable 19/3/26 7PM)
static inline float ScoreShot(float cue2Ghost,
    float tgt2Pocket,
    bool  correctGroup,
    bool  involves8)
{
    float base = 2000.0f - (cue2Ghost + tgt2Pocket);   // prefer close shots
    if (!correctGroup)  base -= 400.0f;                  // penalty
    if (involves8)      base += 150.0f;                  // a bit more desirable
    return base;
}*/

// Checks if line segment is clear of obstructing balls
// ────────────────────────────────────────────────────────────────
//   1.  Low-level helpers – IsPathClear & FindFirstHitBall
// ────────────────────────────────────────────────────────────────
//[00000]

//  Test if the capsule [ start … end ] (radius = BALL_RADIUS)
//  intersects any ball except the ids we want to ignore.
bool IsPathClear(D2D1_POINT_2F start, D2D1_POINT_2F end, int ignoredBallId1, int ignoredBallId2, float clearanceMult /*= 2.02f*/) {
    //bool IsPathClear(D2D1_POINT_2F start, D2D1_POINT_2F end, int ignoredBallId1, int ignoredBallId2) {
        // --- FOOLPROOF FIX: Corrected collision radius check ---
        // The path is clear only if the distance from the aim line to the center of any
        // other ball is greater than the sum of their radii (2 * BALL_RADIUS).

        // Industry Standard: Path is clear if no obstructing ball center is within
        // a 2.0x ball radius margin of the line segment.
    const float clearanceRadius = BALL_RADIUS * clearanceMult;
    const float clearanceRadiusSq = clearanceRadius * clearanceRadius;
    //const float clearanceRadius = BALL_RADIUS * 2.02f; // Added slight margin
    //const float clearanceRadiusSq = clearanceRadius * clearanceRadius;

    // 1. Ball obstruction check
    for (const Ball& b : balls) {
        if (b.isPocketed) continue;
        if (b.id == ignoredBallId1 || b.id == ignoredBallId2) continue;

        // Use a slightly larger radius for the check to be more conservative and avoid grazing shots.
        if (PointToLineSegmentDistanceSq(D2D1::Point2F(b.x, b.y), start, end) < clearanceRadiusSq) {
            return false; // Path is blocked by another ball
        }
    }

    // 2. Rim intersection check
    D2D1_POINT_2F vertices[12] = {
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE }, { TABLE_LEFT + CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS },
        { TABLE_RIGHT - CHAMFER_SIZE, TABLE_TOP + INNER_RIM_THICKNESS }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + CHAMFER_SIZE },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE }, { TABLE_RIGHT - CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS },
        { TABLE_LEFT + CHAMFER_SIZE, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - CHAMFER_SIZE },
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + CHAMFER_SIZE / 2 }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - CHAMFER_SIZE / 2 }
    };
    D2D1_POINT_2F segments[12][2] = {
        { vertices[1], vertices[2] }, { vertices[2], vertices[3] },
        { vertices[3], vertices[11] }, { vertices[11], vertices[10] },
        { vertices[10], vertices[4] }, { vertices[4], vertices[5] },
        { vertices[5], vertices[6] }, { vertices[6], vertices[7] },
        { vertices[7], vertices[9] }, { vertices[9], vertices[8] },
        { vertices[8], vertices[0] }, { vertices[0], vertices[1] }
    };

    // --- BUG FIX: AI Volume Sweep Rim Check ---
        // Previously used a zero-width raycast which allowed the AI to take shots that grazed
        // chamfer tips, causing the physics engine (and Kibitzer) to bounce them.
        // We now sample the path to ensure the actual BALL volume clears the rims.
    float pathDx = end.x - start.x;
    float pathDy = end.y - start.y;
    float pathLen = sqrtf(pathDx * pathDx + pathDy * pathDy);

    if (pathLen > 1e-4f) {
        int steps = (int)(pathLen / (BALL_RADIUS * 0.5f)); // Sample every half radius for safety
        if (steps < 1) steps = 1;

        for (int step = 0; step <= steps; ++step) {
            D2D1_POINT_2F pt = {
                start.x + pathDx * ((float)step / steps),
                start.y + pathDy * ((float)step / steps)
            };

            for (int j = 0; j < 12; ++j) {
                // [+] BUG FIX: Slightly loosen the rim bounding box and widen the pocket mouth safe-zone
// This prevents the AI from falsely assuming valid shots are blocked by the V-cut tips!
                if (PointToLineSegmentDistanceSq(pt, segments[j][0], segments[j][1]) < (BALL_RADIUS * 0.90f) * (BALL_RADIUS * 0.90f)) {
                    bool insidePocketMouth = false;
                    for (int p = 0; p < 6; ++p) {
                        float acceptanceRadius = GetPocketVisualRadius(p) * 1.5f; // Generous safe zone
                        if (GetDistanceSq(pt.x, pt.y, pocketPositions[p].x, pocketPositions[p].y) < acceptanceRadius * acceptanceRadius) {
                            insidePocketMouth = true;
                            break;
                        }
                    }
                    if (!insidePocketMouth) return false; // Volumetric path blocked by rim
                }
            }
        }
    }

    return true; // Path is clear
}

/*//  Test if the capsule [ start … end ] (radius = BALL_RADIUS)
//  intersects any ball except the ids we want to ignore.
bool IsPathClear(D2D1_POINT_2F start, D2D1_POINT_2F end, int ignoredBallId1, int ignoredBallId2) {
    // --- FOOLPROOF FIX: Check for collisions against other balls AND the V-Cut inner rim ---

    // 1) Ball obstruction check (capsule vs centers)
    // Use a conservative radius so lines grazing balls are considered blocked.
    const float capsuleRadius = BALL_RADIUS * 1.05f; // a touch bigger than ball radius
    const float capsuleRadiusSq = capsuleRadius * capsuleRadius;
    for (const Ball& b : balls) {
        if (b.isPocketed) continue;
        if (b.id == ignoredBallId1 || b.id == ignoredBallId2) continue;
        float d2 = PointToLineSegmentDistanceSq(D2D1::Point2F(b.x, b.y), start, end);
        if (d2 < capsuleRadiusSq) return false;
    }

    // 2) Rim intersection check — allow intersections that occur inside pocket mouths.
    const float vCutDepth = 35.0f; // keep in sync with CheckCollisions()
    D2D1_POINT_2F vertices[12] = {
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + vCutDepth }, { TABLE_LEFT + vCutDepth, TABLE_TOP + INNER_RIM_THICKNESS },
        { TABLE_RIGHT - vCutDepth, TABLE_TOP + INNER_RIM_THICKNESS }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + vCutDepth },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - vCutDepth }, { TABLE_RIGHT - vCutDepth, TABLE_BOTTOM - INNER_RIM_THICKNESS },
        { TABLE_LEFT + vCutDepth, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - vCutDepth },
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - vCutDepth / 2 }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + vCutDepth / 2 },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + vCutDepth / 2 }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - vCutDepth / 2 }
    };
    D2D1_POINT_2F segments[12][2] = {
        { vertices[1], vertices[2] }, { vertices[2], vertices[3] },
        { vertices[3], vertices[11] }, { vertices[11], vertices[10] },
        { vertices[10], vertices[4] }, { vertices[4], vertices[5] },
        { vertices[5], vertices[6] }, { vertices[6], vertices[7] },
        { vertices[7], vertices[9] }, { vertices[9], vertices[8] },
        { vertices[8], vertices[0] }, { vertices[0], vertices[1] }
    };

    D2D1_POINT_2F intersection;
    for (int j = 0; j < 12; ++j) {
        if (LineSegmentIntersection(start, end, segments[j][0], segments[j][1], intersection)) {
            // If intersection point is inside/near a pocket opening, treat as non-blocking.
            bool insidePocket = false;
            for (int p = 0; p < 6; ++p) {
                float pr = (p == 1 || p == 4) ? MIDDLE_HOLE_VISUAL_RADIUS : CORNER_HOLE_VISUAL_RADIUS;
                const float pocketTolerance = 6.0f; // forgiveness so slightly off-center shots count as into the mouth
                float acceptance = pr + pocketTolerance;
                if (GetDistanceSq(intersection.x, intersection.y, pocketPositions[p].x, pocketPositions[p].y) <= (acceptance * acceptance)) {
                    insidePocket = true;
                    break;
                }
            }
            if (insidePocket) continue; // allow the line through the pocket mouth
            return false; // real rim hit outside any pocket mouth — blocked
        }
    }

    // No blocking ball or rim intersection
    return true;
}*/

/*bool IsPathClear(D2D1_POINT_2F start, D2D1_POINT_2F end, int ignoredBallId1, int ignoredBallId2) {
    // --- FOOLPROOF FIX 1: Check for collisions against other balls AND the new V-Cut rim ---

    // 1. Check for obstructing balls (this part of the logic is correct and preserved)
    for (const Ball& b : balls) {
        if (b.isPocketed) continue;
        if (b.id == ignoredBallId1 || b.id == ignoredBallId2) continue;

        float distSq = PointToLineSegmentDistanceSq(D2D1::Point2F(b.x, b.y), start, end);
        if (distSq < (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f)) {
            return false; // Path is blocked by another ball
        }
    }

    // 2. NEW: Check if the shot path intersects with any of the 12 inner rim segments.
    // This uses the exact same geometry as the physics engine for perfect accuracy.
    const float vCutDepth = 35.0f; // This MUST match the value in CheckCollisions
    D2D1_POINT_2F vertices[12] = {
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + vCutDepth }, { TABLE_LEFT + vCutDepth, TABLE_TOP + INNER_RIM_THICKNESS },
        { TABLE_RIGHT - vCutDepth, TABLE_TOP + INNER_RIM_THICKNESS }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + vCutDepth },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_BOTTOM - vCutDepth }, { TABLE_RIGHT - vCutDepth, TABLE_BOTTOM - INNER_RIM_THICKNESS },
        { TABLE_LEFT + vCutDepth, TABLE_BOTTOM - INNER_RIM_THICKNESS }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_BOTTOM - vCutDepth },
        { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - vCutDepth / 2 }, { TABLE_LEFT + INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + vCutDepth / 2 },
        { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 + vCutDepth / 2 }, { TABLE_RIGHT - INNER_RIM_THICKNESS, TABLE_TOP + TABLE_HEIGHT / 2 - vCutDepth / 2 }
    };
    D2D1_POINT_2F segments[12][2] = {
        { vertices[1], vertices[2] }, { vertices[2], vertices[3] },
        { vertices[3], vertices[11] }, { vertices[11], vertices[10] },
        { vertices[10], vertices[4] }, { vertices[4], vertices[5] },
        { vertices[5], vertices[6] }, { vertices[6], vertices[7] },
        { vertices[7], vertices[9] }, { vertices[9], vertices[8] },
        { vertices[8], vertices[0] }, { vertices[0], vertices[1] }
    };

    D2D1_POINT_2F intersection;
    for (int j = 0; j < 12; ++j) {
        if (LineSegmentIntersection(start, end, segments[j][0], segments[j][1], intersection)) {
            return false; // Path intersects with the inner rim.
        }
    }

    return true; // Path is clear of both balls and the rim.
}*/

/*bool IsPathClear(D2D1_POINT_2F start,
    D2D1_POINT_2F end,
    int ignoredBallId1,
    int ignoredBallId2)
{
    float dx = end.x - start.x;
    float dy = end.y - start.y;
    float lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-3f) return true;             // degenerate → treat as clear

    for (const Ball& b : balls)
    {
        if (b.isPocketed)      continue;
        if (b.id == ignoredBallId1 ||
            b.id == ignoredBallId2)             continue;

        // project ball centre onto the segment
        float t = ((b.x - start.x) * dx + (b.y - start.y) * dy) / lenSq;
        t = std::clamp(t, 0.0f, 1.0f);

        float cx = start.x + t * dx;
        float cy = start.y + t * dy;

        if (GetDistanceSq(b.x, b.y, cx, cy) < (BALL_RADIUS * BALL_RADIUS))
            return false;                       // blocked
    }
    return true;
}*/

//  Cast an (infinite) ray and return the first non-pocketed ball hit.
//  `hitDistSq` is distance² from the start point to the collision point.
Ball* FindFirstHitBall(D2D1_POINT_2F start,
    float        angle,
    float& hitDistSq)
{
    Ball* hitBall = nullptr;
    float  bestSq = std::numeric_limits<float>::max();
    float  cosA = cosf(angle);
    float  sinA = sinf(angle);

    // [+] BUG FIX: The collision radius for two balls is 2 * BALL_RADIUS, not 1 * BALL_RADIUS!
    const float collisionRadius = BALL_RADIUS * 2.0f;
    const float collisionRadiusSq = collisionRadius * collisionRadius;

    for (Ball& b : balls)
    {
        if (b.id == 0 || b.isPocketed) continue;         // ignore cue & sunk balls

        float relX = b.x - start.x;
        float relY = b.y - start.y;
        float proj = relX * cosA + relY * sinA;          // distance along the ray

        if (proj <= 0) continue;                         // behind cue

        // closest approach of the ray to the sphere centre
        float closestX = start.x + proj * cosA;
        float closestY = start.y + proj * sinA;
        float dSq = GetDistanceSq(b.x, b.y, closestX, closestY);

        if (dSq <= collisionRadiusSq)            // intersection
        {
            float back = sqrtf(collisionRadiusSq - dSq);
            float collDist = proj - back;                // front surface
            float collSq = collDist * collDist;
            if (collSq < bestSq)
            {
                bestSq = collSq;
                hitBall = &b;
            }
        }
    }
    hitDistSq = bestSq;
    return hitBall;
}

// Basic check for reasonable AI aim angles (optional)
bool IsValidAIAimAngle(float angle) {
    // Placeholder - could check for NaN or infinity if calculations go wrong
    return isfinite(angle);
}

//midi func = start
// midi func

