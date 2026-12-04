// ==============================================================================
//  OriginalRulesReference.inc
//  VERBATIM copy of your V76 rules functions: ProcessShotResults, AssignPlayerBallTypes,
//  RecountEightBallGroupProgressFromTable, FinalizeGame, CheckGameOverConditions, SwitchTurns,
//  CheckAndTransitionToPocketChoice, RespawnBall, HandleCheatDropPocket, ReRackStraightPool,
//  IsWrongTargetForCurrentPlayer.  Used ONLY by Tests/RulesTests.cpp, which feeds identical random
//  game states to this original code and to pool::Rules and requires identical results.
//  Not part of the game build.
// ==============================================================================
// ---- ProcessShotResults (source line 8705) ----
void ProcessShotResults() {
    // [+] BUG FIX: Clear all HUD text animation counters at the start of
    // processing. Previously, if a player took their ball-in-hand shot
    // quickly after a foul, the foulDisplayCounter from the previous turn
    // was still ticking down. This caused the "FOUL!" text to briefly
    // overlap or flash before "SHOOT AGAIN!" on a perfectly legal shot.
    foulDisplayCounter = 0;
    shootAgainDisplayCounter = 0;
    comboShotDisplayCounter = 0;

    bool cueBallPocketedThisTurn = false; // Renamed to avoid conflict
    bool eightBallPocketedThisTurn = false; // Renamed
    bool nineBallPocketedThisTurn = false; // NEW variable for 9-Ball
    bool playerContinuesTurn = false;
    int numberedBallsPocketedThisTurn = 0;

    // --- Step 1: Check pocketed balls ---
    for (int id : pocketedThisTurn) {
        Ball* b = GetBallById(id);
        if (currentGameType == GameType::NINE_BALL && b && b->id == 9) nineBallPocketedThisTurn = true;
        if (!b) continue;

        if (b->id == 0) {
            cueBallPocketedThisTurn = true;
        }
        else if (b->id == 8 && currentGameType == GameType::EIGHT_BALL_MODE) { // Only track 8-ball pocketing in 8-ball mode
            eightBallPocketedThisTurn = true;
        }

        // [+] FIX: Decrement ballsOnTableCount for ALL pocketed object balls (including the 8-ball)
        // Previously, the 8-ball fell into the "else if" above and skipped this decrement,
        // causing Practice Mode to never reach 0 balls and never trigger a re-rack.
        if (b->id > 0 && b->id <= 15) {
            numberedBallsPocketedThisTurn++;
            if (currentGameType != GameType::NINE_BALL || g_isPracticeMode) ballsOnTableCount--; // Decrement balls on table count (9-ball handles this differently, unless practice)

            // Score for Straight Pool
            if (currentGameType == STRAIGHT_POOL) {
                if (currentPlayer == 1) player1StraightPoolScore++;
                else if (!g_isPracticeMode) player2StraightPoolScore++; // Don't score for P2 in practice
                playerContinuesTurn = true; // Player continues in Straight Pool if they pocket any numbered ball (Practice mode handles this separately)
            }
            // Score/Continuation logic for 8-Ball (needs assigned types)
            else if (currentGameType == GameType::EIGHT_BALL_MODE) {
                PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;

                // Do NOT increment ballsPocketedCount here.
                // Group progress must represent actual table state, not merely
                // which player shot the ball in. The recount below updates both
                // players' counts from all currently pocketed balls.
                if (shootingPlayer.assignedType != BallType::NONE &&
                    b->id != 8 &&
                    b->type == shootingPlayer.assignedType) {
                    playerContinuesTurn = true; // Continues turn if own ball pocketed
                }
            }
            // Continuation logic for 9-Ball
            else if (currentGameType == GameType::NINE_BALL) {
                if (b->id != 9) { // Pocketing any ball *except* the 9-ball
                    playerContinuesTurn = true;
                }
                // If 9-ball is pocketed, game over is checked later
            }
        }
    }


    // 8-Ball safety sync:
    // Once groups are assigned, rebuild both players' group counts from the
    // real table state. This fixes opponent-ball pockets, combo pockets, and
    // rare manual-counter drift before game-over / on-8-ball checks occur.
    if (currentGameType == GameType::EIGHT_BALL_MODE &&
        player1Info.assignedType != BallType::NONE) {
        RecountEightBallGroupProgressFromTable();
    }

    // --- PRACTICE MODE LOGIC ---
    if (g_isPracticeMode) {
        // [+] FIX: Sync player stats so the Balls Pocketed Indicator panels
// correctly display pocketed Solids (Left) and Stripes (Right) in Practice Mode.
        PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;
        for (int id : pocketedThisTurn) {
            Ball* b = GetBallById(id);
            if (b && b->id != 0 && b->id != 8) {
                if (shootingPlayer.assignedType == BallType::NONE) {
                    AssignPlayerBallTypes(b->type, true);
                }
            }
        }
        PlayerInfo& otherPlayer = (currentPlayer == 1) ? player2Info : player1Info;
        if (otherPlayer.assignedType == BallType::NONE && shootingPlayer.assignedType != BallType::NONE) {
            otherPlayer.assignedType = (shootingPlayer.assignedType == BallType::SOLID) ? BallType::STRIPE : BallType::SOLID;
        }
        if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType != BallType::NONE) {
            RecountEightBallGroupProgressFromTable();
        }

        // [+] FIX: We must update the lowest ball for 9-Ball in Practice Mode 
        // so the visual wave/pulse effect advances to the next target!
        if (currentGameType == GameType::NINE_BALL) {
            UpdateLowestBall();
        }

        foulDisplayCounter = 0;
        shootAgainDisplayCounter = 0;
        comboShotDisplayCounter = 0;
        consecutivePocketShotStreak = 0;

        // [+] BUG FIX: Re-rack priority must override scratching. If both happen 
        // simultaneously, the table MUST re-rack (which resets the cue ball anyway).
        if (ballsOnTableCount == 0) {
            // [+] FIX: Reset player stats so the indicator panels clear properly on re-rack
            player1Info.assignedType = BallType::NONE;
            player1Info.ballsPocketedCount = 0;
            player2Info.assignedType = BallType::NONE;
            player2Info.ballsPocketedCount = 0;
            ReRackPracticeMode();
        }
        else if (cueBallPocketedThisTurn) {
            RespawnCueBall(false);
            // RespawnCueBall sets state to BALL_IN_HAND_P1
        }
        else {
            // Always let the player shoot again!
            currentGameState = PLAYER1_TURN;
        }
        pocketedThisTurn.clear();
        return;
    }
    // --- END PRACTICE MODE LOGIC ---

    auto StartPocketHudAnimation = [&]() {
        if (g_isPracticeMode || numberedBallsPocketedThisTurn <= 0) return;

        // [+] FIX: Count ONLY the shooter's own-group balls pocketed this shot.
        // Opponent balls in 8-Ball (and non-lowest balls in 9-Ball) must NOT
        // count toward the COMBO SHOT! streak, otherwise pocketing an opponent's
        // ball legally will cause "COMBO SHOT!" to incorrectly fire on the next
        // legal pocket.  Pocketing only opponent (or other non-own) balls breaks
        // the streak entirely.
        int ownGroupPocketedThisShot = 0;
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            PlayerInfo& shooterInfo = (currentPlayer == 1) ? player1Info : player2Info;
            if (shooterInfo.assignedType != BallType::NONE) {
                for (int id : pocketedThisTurn) {
                    Ball* b = GetBallById(id);
                    if (b && b->id > 0 && b->id != 8 && b->type == shooterInfo.assignedType) {
                        ownGroupPocketedThisShot++;
                    }
                }
            }
            else {
                // Open table (right after assignment): treat every numbered ball
                // pocketed as an "own-group" tick for the just-assigned group.
                for (int id : pocketedThisTurn) {
                    Ball* b = GetBallById(id);
                    if (b && b->id > 0 && b->id != 8) ownGroupPocketedThisShot++;
                }
            }
        }
        else if (currentGameType == GameType::NINE_BALL) {
            // 9-Ball: any legal numbered pocket counts as a streak tick (lowest
            // ball is what determines legality, not group ownership).
            for (int id : pocketedThisTurn) {
                Ball* b = GetBallById(id);
                if (b && b->id > 0 && b->id != 0) ownGroupPocketedThisShot++;
            }
        }
        else { // STRAIGHT_POOL: every legal numbered pocket counts
            for (int id : pocketedThisTurn) {
                Ball* b = GetBallById(id);
                if (b && b->id > 0) ownGroupPocketedThisShot++;
            }
        }

        if (ownGroupPocketedThisShot <= 0) {
            // Only opponent (or other non-own) balls were pocketed this shot.
            // Break any existing streak so the next legal own-group pocket
            // starts a fresh streak of 1 (no COMBO).  Show nothing here.
            consecutivePocketShotStreak = 0;
            comboShotDisplayCounter = 0;
            shootAgainDisplayCounter = 0;
            return;
        }

        // Count legal successful pocketing shots across the same player's continued run.
        // This fixes COMBO SHOT! not appearing when balls are pocketed on consecutive shots.
        consecutivePocketShotStreak++;

        // COMBO SHOT! appears either when:
        // 1) two or more of the shooter's OWN-GROUP balls were pocketed in this single shot, OR
        // 2) this is the 2nd+ consecutive legal pocketing shot (own-group) in the same run.
        if (ownGroupPocketedThisShot >= 2 || consecutivePocketShotStreak >= 2) {
            comboShotDisplayCounter = HUD_TEXT_ANIMATION_FRAMES;
            shootAgainDisplayCounter = 0;
        }
        else {
            shootAgainDisplayCounter = HUD_TEXT_ANIMATION_FRAMES;
            comboShotDisplayCounter = 0;
        }
    };

    // --- Step 2: Check Fouls (Must happen before checking Game Over) ---
    bool turnFoul = false;
    if (cueBallPocketedThisTurn) {
        turnFoul = true;
    }
    else if (isPushOutShot) {
        // Only foul on a push-out is a scratch, which is already handled.
        // No foul for not hitting lowest ball or rail.
        turnFoul = false;
        isPushOutShot = false; // The push-out shot has been taken
    }
    else {
        Ball* firstHit = GetBallById(firstHitBallIdThisShot);
        if (!firstHit) { // Rule: Hitting nothing is a foul
            turnFoul = true;
        }
        // 8-Ball specific foul checks
        else if (currentGameType == GameType::EIGHT_BALL_MODE) {
            PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;

            // [+] FIX: Use the SHOOTER's assigned type as the guard, not
            // player1Info's. Previously the code gated on
            // "player1Info.assignedType != NONE" which is the wrong
            // reference: in a (rare) state where P1's type is NONE but
            // P2's is assigned, the entire 8-Ball foul check would be
            // skipped — or vice versa. Using the shooter's own type
            // makes the check correct regardless of which player shoots.
            if (shootingPlayer.assignedType != BallType::NONE) {
                // [+] FIX: Defensive — verify the first-hit ball is a
                // valid, non-pocketed object ball. If it's nullptr, the
                // cue, or already pocketed, treat the shot as a legal
                // miss (no "wrong first hit" foul). This protects against
                // any stale-state scenario where firstHitBallIdThisShot
                // holds an old, invalid value.
                bool firstHitIsValidObject = (firstHit != nullptr
                    && firstHit->id > 0
                    && firstHit->id != 0
                    && !firstHit->isPocketed);

                if (firstHitIsValidObject) {
                    // IMPORTANT:
                    // ballsPocketedCount has already been synced from the table state,
                    // so it includes balls pocketed during THIS shot.
                    // For foul logic, we must know whether the shooter was on the
                    // 8-ball BEFORE the cue ball was struck.
                    int pocketedThisShotOfShootersGroup = 0;
                    for (int id : pocketedThisTurn) {
                        Ball* pocketedBall = GetBallById(id);
                        if (pocketedBall &&
                            pocketedBall->id > 0 &&
                            pocketedBall->id != 8 &&
                            pocketedBall->type == shootingPlayer.assignedType) {
                            ++pocketedThisShotOfShootersGroup;
                        }
                    }

                    int shootersGroupCountBeforeShot =
                        std::max(0, shootingPlayer.ballsPocketedCount - pocketedThisShotOfShootersGroup);

                    bool wasOnEightBall =
                        (shootingPlayer.assignedType != BallType::NONE &&
                            shootersGroupCountBeforeShot >= 7);

                    if (wasOnEightBall) {
                        if (firstHit->id != 8) turnFoul = true; // Must hit 8-ball first when on it
                    }
                    else {
                        if (firstHit->type != shootingPlayer.assignedType && firstHit->id != 8) {
                            turnFoul = true;
                        }
                        else if (firstHit->id == 8) { // Hitting 8-ball first when not on it
                            turnFoul = true;
                        }
                    }
                }
                // If firstHitIsValidObject is false (no valid first hit
                // recorded this shot), the "Hitting nothing is a foul"
                // check above already set turnFoul = true via the
                // if (!firstHit) branch. So nothing more to do here.
            }
        }
        // 9-Ball specific foul checks
        else if (currentGameType == GameType::NINE_BALL) {
            if (firstHit->id != lowestBallOnTable) {
                turnFoul = true; // Must hit lowest ball first
            }
            else if (!railHitAfterContact && numberedBallsPocketedThisTurn == 0 && !nineBallPocketedThisTurn) {
                turnFoul = true; // Legal hit, but no ball pocketed AND no rail hit after contact
            }
        }
        // Straight Pool has no "wrong ball first" foul.
    }

    foulCommitted = turnFoul;

    // --- Step 3: Check Game Over (Now that foul flag is set) ---
    if (currentGameType == GameType::EIGHT_BALL_MODE && eightBallPocketedThisTurn) {
        CheckGameOverConditions(true, cueBallPocketedThisTurn);
    }
    else if (currentGameType == GameType::NINE_BALL && nineBallPocketedThisTurn) {
        CheckGameOverConditions(true, cueBallPocketedThisTurn);
    }
    else if (currentGameType == GameType::STRAIGHT_POOL) {
        CheckGameOverConditions(false, cueBallPocketedThisTurn);
    }

    if (currentGameState == GAME_OVER) {
        consecutivePocketShotStreak = 0;
        pocketedThisTurn.clear();
        return;
    }

    // --- Step 4: State Transitions ---
    bool straightPoolNeedsRerack = (currentGameType == GameType::STRAIGHT_POOL && ballsOnTableCount <= 1);

    if (foulCommitted) {
        if (turnFoul && !g_isPracticeMode) {
            foulDisplayCounter = HUD_TEXT_ANIMATION_FRAMES; // Restart FOUL! zoom animation
            shootAgainDisplayCounter = 0;
            comboShotDisplayCounter = 0;
            consecutivePocketShotStreak = 0;
            // [+] NEW: If the foul was a scratch (cue ball pocketed), also
            // arm the dedicated "Scratch!" HUD counter. The HUD draw block
            // prioritizes scratch over the general "FOUL!" text so the
            // player sees the more specific message. Same red color and
            // font as FOUL! — only the text content differs. Other foul
            // types (wrong ball first, no rail, etc.) leave this counter
            // at 0 and the general "FOUL!" text is shown instead.
            if (cueBallPocketedThisTurn) {
                g_scratchDisplayCounter = HUD_TEXT_ANIMATION_FRAMES;
            }
        }
        if (turnFoul && foulDisplayCounter <= 0) foulDisplayCounter = 120; // Show "FOUL!" text

        // [+] NEW: Play Foul Sound
        if (!g_soundEffectsMuted) {
            PlayGameSound(IDR_WAV_FOUL);
        }

        if (currentGameType == GameType::NINE_BALL) {
            if (currentPlayer == 1) player1ConsecutiveFouls++;
            else player2ConsecutiveFouls++;

            // Check 3-foul rule
            if (player1ConsecutiveFouls >= 3) {
                FinalizeGame(2, 1, L"3 Consecutive Fouls");
                pocketedThisTurn.clear();
                return;
            }
            if (player2ConsecutiveFouls >= 3) {
                FinalizeGame(1, 2, L"3 Consecutive Fouls");
                pocketedThisTurn.clear();
                return;
            }
        }

        SwitchTurns();

        // [+] FIX: Ensure Straight Pool re-racks even if a foul occurs on the 14th/15th ball
        if (straightPoolNeedsRerack) {
            ReRackStraightPool();
            // ReRackStraightPool might resume regular play. Force it back to Ball-In-Hand due to the foul!
            RespawnCueBall(false);
        }
        else {
            RespawnCueBall(false); // Ball-in-hand anywhere
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType == BallType::NONE && numberedBallsPocketedThisTurn > 0) {
        // 8-Ball: Assign types on break or first legal pocket
        BallType firstType = BallType::NONE;
        for (int id : pocketedThisTurn) {
            Ball* b = GetBallById(id);
            if (b && b->id > 0 && b->id != 8) {
                firstType = (b->id < 8) ? BallType::SOLID : BallType::STRIPE;
                break;
            }
        }
        if (firstType != BallType::NONE) {
            // Assign groups, then recount from actual table state.
            // Do not credit only one ball here: the assignment shot may have
            // pocketed multiple object balls from either group.
            AssignPlayerBallTypes(firstType, false);
            RecountEightBallGroupProgressFromTable();
        }
        playerContinuesTurn = true; // Ensure turn continues
        StartPocketHudAnimation();
        CheckAndTransitionToPocketChoice(currentPlayer); // Check if now on 8-ball

    }
    else if (straightPoolNeedsRerack) {
        // Straight Pool: Trigger normal re-rack
        StartPocketHudAnimation();
        ReRackStraightPool();
    }
    else if (playerContinuesTurn) {
        // Player legally pocketed a ball
        if (currentPlayer == 1) player1ConsecutiveFouls = 0; // Reset foul count on legal pocket
        else player2ConsecutiveFouls = 0;

        if (isOpeningBreakShot && currentGameType == GameType::NINE_BALL) {
            isPushOutAvailable = true; // Turn continues, but next player gets push-out option
            SwitchTurns(); // Turn *does* switch, opponent decides push-out
        }
        else {
            StartPocketHudAnimation();

            if (currentGameType == GameType::EIGHT_BALL_MODE) {
                CheckAndTransitionToPocketChoice(currentPlayer);
            }
            else if (currentGameType == GameType::NINE_BALL) {
                UpdateLowestBall();
                currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
            }
            else { // Straight Pool
                currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
            }
        }
    }
    else { // Missed shot or push-out
        if (isOpeningBreakShot && currentGameType == GameType::NINE_BALL) {
            isPushOutAvailable = true; // Legal break, no pocket, opponent gets push-out
        }
        // Miss/no continued legal pocket breaks the consecutive pocket streak.
        // [+] NEW: A missed shot (or 8-Ball opponent-only pocket) breaks the streak
        // so the next legal own-group pocket starts a fresh streak of 1 (no COMBO).
        consecutivePocketShotStreak = 0;
        comboShotDisplayCounter = 0;
        shootAgainDisplayCounter = 0;

        // Missed or pocketed opponent's ball (in 8-ball)
        SwitchTurns();
    }

    if (isOpeningBreakShot) isOpeningBreakShot = false; // Consume break shot flag
    pocketedThisTurn.clear(); // Clear for the next turn

        // [+] NEW: After shot results are finalized, send authoritative
    // state sync to the remote opponent so both sides are in lockstep.
    if (gameMode == NETWORK_PLAY && g_netConnected && g_netAuthDone) {
        NetSendStateSync();
    }

       // [+] NEW: Finalize trails for the completed shot to be drawn on the next turn
    g_lastShotTrails = g_tempShotTrails;
    g_tempShotTrails.clear();
}

// ---- AssignPlayerBallTypes (source line 9197) ----
bool AssignPlayerBallTypes(BallType firstPocketedType, bool creditShooter /*= true*/)
{
    if (firstPocketedType != SOLID && firstPocketedType != STRIPE)
        return false;                                 // safety

    /* ---------------------------------------------------------
       1.  Decide the groups
    --------------------------------------------------------- */
    if (currentPlayer == 1)
    {
        player1Info.assignedType = firstPocketedType;
        player2Info.assignedType =
            (firstPocketedType == SOLID) ? STRIPE : SOLID;
    }
    else
    {
        player2Info.assignedType = firstPocketedType;
        player1Info.assignedType =
            (firstPocketedType == SOLID) ? STRIPE : SOLID;
    }

    /* ---------------------------------------------------------
       2.  Count the very ball that made the assignment
    --------------------------------------------------------- */
    if (creditShooter)
    {
        if (currentPlayer == 1)
            ++player1Info.ballsPocketedCount;
        else
            ++player2Info.ballsPocketedCount;
    }
    return true;
}

// ---- RecountEightBallGroupProgressFromTable (source line 9237) ----
void RecountEightBallGroupProgressFromTable()
{
    if (currentGameType != GameType::EIGHT_BALL_MODE) return;

    if (player1Info.assignedType == BallType::NONE ||
        player2Info.assignedType == BallType::NONE) {
        return;
    }

    player1Info.ballsPocketedCount = 0;
    player2Info.ballsPocketedCount = 0;

    for (const Ball& b : balls) {
        if (!b.isPocketed) continue;
        if (b.id == 0 || b.id == 8) continue;

        if (b.type == player1Info.assignedType) {
            ++player1Info.ballsPocketedCount;
        }
        else if (b.type == player2Info.assignedType) {
            ++player2Info.ballsPocketedCount;
        }
    }
}

// ---- FinalizeGame (source line 9285) ----
void FinalizeGame(int winner, int loser, const std::wstring& reason) {
    // 1. Set the game over message
    PlayerInfo& winnerInfo = (winner == 1) ? player1Info : player2Info;
    gameOverMessage = winnerInfo.name + L" Wins! " + reason;

    // [+] NEW: Play Win/Loss Sound Logic
    if (!g_soundEffectsMuted) {
        // If playing against AI, distinguish between Winning and Losing
        if (gameMode == HUMAN_VS_AI) {
            if (winner == 1) {
                // Human Won -> Play Won Sound
                PlayGameSound(IDR_WAV_WON);
            }
            else {
                // AI Won (Human Lost) -> Play Loss Sound
                PlayGameSound(IDR_WAV_LOSS);
            }
        }
        else {
            // Human vs Human (or Practice): Always play Won sound for the victor
            PlayGameSound(IDR_WAV_WON);
        }
    }

    // 2. Update statistics based on the game mode and outcome (Bypass for Demo Mode)
    if (!g_isDemoMode) {
        if (gameMode == HUMAN_VS_AI) {
            // --- FOOLPROOF FIX: Use a strict if/else block ---
            // This guarantees that ONLY the winner's stats are updated.
            if (winner == 1) { // Human (P1) is the winner
                g_stats.p1_wins++;
                // The AI's loss count is implicitly tracked by P1's wins.
            }
            else { // AI (P2) is the winner
                g_stats.ai_wins++;
                g_stats.p1_losses++;
            }
        }
        else { // Human vs Human
            g_stats.human_vs_human_games++;
        }
        SaveSettings();
    }

    // 4. Set the final game state
    currentGameState = GAME_OVER;
}

// ---- CheckGameOverConditions (source line 9364) ----
void CheckGameOverConditions(bool eightBallPocketed, bool cueBallPocketed) {
    if (g_isPracticeMode) return; // No game over in practice mode
    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        // --- 8-Ball Game Over Logic --- (eightBallPocketed means 8-ball)
        if (!eightBallPocketed) return; // Only check if 8-ball was pocketed this turn

        int shooterId = currentPlayer;
        int opponentId = (currentPlayer == 1) ? 2 : 1;
        PlayerInfo& shooterInfo = (shooterId == 1) ? player1Info : player2Info;

        // Handle 8-ball on break (re-spot) - This check should ideally be in ProcessShotResults *before* calling this
        if (player1Info.assignedType == BallType::NONE) {
            Ball* b = GetBallById(8);
            if (b) { b->isPocketed = false; b->x = RACK_POS_X; b->y = RACK_POS_Y; b->vx = b->vy = 0; }
            // Don't end game, foul may apply if cue was also pocketed (handled in ProcessShotResults)
            // Need to prevent this function from proceeding if it was break. Add check in ProcessShotResults?
            // Let's assume ProcessShotResults handles the break case and doesn't call this func if 8-ball pocketed on break.
            return; // Avoid game over on break
        }

        int calledPocket = (shooterId == 1) ? calledPocketP1 : calledPocketP2;
        int actualPocket = lastEightBallPocketIndex; // Updated in CheckPockets

        // Check if player had cleared their group *before* this shot finished.
        // ballsPocketedCount includes balls made *this* turn.
        int ballsNeeded = 7;

        // IMPORTANT:
        // ballsPocketedCount has already been synced from the actual table state,
        // so if the shooter sank their 7th group ball and the 8-ball in the same
        // shot, the raw count would already be 7. That must NOT be a legal win.
        // Subtract this shot's newly-pocketed group balls to recover the
        // shooter's group count at the moment the cue ball was struck.
        int pocketedThisShotOfShootersGroup = 0;
        for (int id : pocketedThisTurn) {
            Ball* pocketedBall = GetBallById(id);
            if (pocketedBall &&
                pocketedBall->id > 0 &&
                pocketedBall->id != 8 &&
                pocketedBall->type == shooterInfo.assignedType) {
                ++pocketedThisShotOfShootersGroup;
            }
        }

        int shootersGroupCountBeforeShot =
            std::max(0, shooterInfo.ballsPocketedCount - pocketedThisShotOfShootersGroup);

        bool clearedGroupBeforeShot = (shootersGroupCountBeforeShot >= ballsNeeded);

        bool isLegalWin =
            clearedGroupBeforeShot &&             // Must have cleared group before this shot
            (calledPocket != -1) &&               // Must have called a pocket
            (calledPocket == actualPocket) &&     // Must have gone in the called pocket
            (!cueBallPocketed);                   // Must not have scratched

        std::wstring reason = L"";
        if (cueBallPocketed) reason = L"(Scratched on 8-Ball)";
        else if (!clearedGroupBeforeShot) reason = L"(8-Ball Pocketed Early)";
        else if (calledPocket == -1) reason = L"(Pocket Not Called)";
        else if (calledPocket != actualPocket) reason = L"(8-Ball in Wrong Pocket)";

        if (isLegalWin) {
            FinalizeGame(shooterId, opponentId, L""); // Legal win
        }
        else {
            FinalizeGame(opponentId, shooterId, reason); // Illegal shot, opponent wins
        }

    }
    else if (currentGameType == GameType::NINE_BALL) {
        // --- 9-Ball Game Over Logic --- (eightBallPocketed means 9-ball)
        if (!eightBallPocketed) return; // Not a game-ending shot

        if (foulCommitted) {
            // 9-ball was pocketed, but it was a foul shot (e.g., scratch, wrong ball first)
            RespawnBall(9); // Re-spot the 9-ball
            // Foul is handled by ProcessShotResults (ball-in-hand, etc.)
        }
        else {
            // Legal 9-Ball pocket. This is a WIN.
            int shooterId = currentPlayer;
            int opponentId = (currentPlayer == 1) ? 2 : 1;
            FinalizeGame(shooterId, opponentId, L"Pocketed the 9-Ball");
        }
    }
    else if (currentGameType == STRAIGHT_POOL) {
        // --- Straight Pool Game Over Logic ---
        if (player1StraightPoolScore >= targetScoreStraightPool) {
            FinalizeGame(1, 2, L"Reached Target Score");
        }
        else if (player2StraightPoolScore >= targetScoreStraightPool) {
            FinalizeGame(2, 1, L"Reached Target Score");
        }
        // Otherwise, game continues
    }
}

// ---- SwitchTurns (source line 9661) ----
void SwitchTurns()
{
    currentPlayer = (currentPlayer == 1) ? 2 : 1;
    isAiming = false;
    shotPower = 0.0f;
    currentlyHoveredPocket = -1; // Reset hover

    // [+] NEW: Defensive reset of per-shot foul-tracking flags. These are
    // normally reset at the START of each new shot (in ApplyShot and the
    // mouse/keyboard handlers), but if a path bypasses those resets (e.g.,
    // an aborted shot, a partial state restore, a New Game mid-turn), the
    // flags could leak across turns and cause the next ProcessShotResults
    // call to use stale data — producing a false "wrong ball first" foul
    // on a perfectly legal shot. Resetting here is a safety net.
    firstHitBallIdThisShot = -1;
    cueHitObjectBallThisShot = false;
    railHitAfterContact = false;

    // Reset 8-ball calls (only relevant for 8-ball, but safe to clear always)
    calledPocketP1 = -1;
    calledPocketP2 = -1;
    pocketCallMessage.clear();

    // Foul Handling (Ball-in-hand overrides) - applies to both modes
    if (foulCommitted)
    {
        if (currentPlayer == 1) { // P1 gets ball in hand
            currentGameState = BALL_IN_HAND_P1;
            aiTurnPending = false;
        }
        else { // P2 gets ball in hand
            currentGameState = BALL_IN_HAND_P2;
            aiTurnPending = isPlayer2AI; // Trigger AI placement if needed
        }
        foulCommitted = false; // Consume foul flag
        return;
    }

    // Normal Turn Transition (No Foul)
    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        CheckAndTransitionToPocketChoice(currentPlayer); // Check if new player is on 8-ball
    }
    else if (currentGameType == GameType::NINE_BALL) {
        UpdateLowestBall();
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }
    else { // STRAIGHT_POOL
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) {
            aiTurnPending = true; // Trigger AI's turn
        }
    }
}

// ---- CheckAndTransitionToPocketChoice (source line 9942) ----
void CheckAndTransitionToPocketChoice(int playerID) {
    bool needsToCall = IsPlayerOnEightBall(playerID);

    if (needsToCall) {
        if (playerID == 1) { // Human Player 1
            if (g_isDemoMode) {
                currentGameState = AI_THINKING;
                aiTurnPending = true;
            }
            else {
                currentGameState = CHOOSING_POCKET_P1;
                pocketCallMessage = player1Info.name + L": Choose a pocket for the 8-Ball...";
                if (calledPocketP1 == -1) calledPocketP1 = 2; // Default to bottom-right
            }
        }
        else { // Player 2
            if (isPlayer2AI || g_isDemoMode) {
                // FOOLPROOF FIX: AI doesn't choose here. It transitions to a thinking state.
                // AIMakeDecision will handle the choice and the pocket call.
                currentGameState = AI_THINKING;
                aiTurnPending = true; // Signal the main loop to run AIMakeDecision
            }
            else { // Human Player 2
                currentGameState = CHOOSING_POCKET_P2;
                pocketCallMessage = player2Info.name + L": Choose a pocket for the 8-Ball...";
                if (calledPocketP2 == -1) calledPocketP2 = 2; // Default to bottom-right
            }
        }
    }
    else {
        // Player does not need to call a pocket, proceed to normal turn.
        pocketCallMessage = L"";
        currentGameState = (playerID == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if ((playerID == 2 && isPlayer2AI) || g_isDemoMode) {
            aiTurnPending = true;
        }
    }
}

// ---- RespawnBall (source line 1943) ----
void RespawnBall(int ballId) {
    Ball* ballToRespawn = GetBallById(ballId);
    if (!ballToRespawn || !ballToRespawn->isPocketed) return; // Not pocketed or doesn't exist

    // Place on the foot spot (rack position)
    float targetX = RACK_POS_X;
    float targetY = RACK_POS_Y;

    // Check for overlap and nudge if necessary
    int attempts = 0;
    bool positionFound = false;
    const float collisionThresholdSq = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f);

    while (attempts < 50) {
        positionFound = true;
        for (Ball& b : balls) {
            if (b.id != ballId && !b.isPocketed) {
                if (GetDistanceSq(targetX, targetY, b.x, b.y) < collisionThresholdSq) {
                    positionFound = false;
                    break;
                }
            }
        }

        if (positionFound) break;

        // Nudge downwards if spot is occupied
        targetY += BALL_RADIUS * 0.5f;
        // Simple boundary check
        if (targetY > TABLE_BOTTOM - BALL_RADIUS) targetY = RACK_POS_Y - BALL_RADIUS * 2.0f; // wrap around
        attempts++;
    }

    ballToRespawn->x = targetX;
    ballToRespawn->y = targetY;
    ballToRespawn->vx = 0;
    ballToRespawn->vy = 0;
    ballToRespawn->isPocketed = false;
}

// ---- HandleCheatDropPocket (source line 1983) ----
void HandleCheatDropPocket(Ball* b, int p) {
    // Glitch #3 Fix: Atomic check. Only process if not already pocketed.
    if (!b || b->isPocketed) return;

    // [+] NEW: Record history before processing logic changes
    bool playerWasOn8 = IsPlayerOnEightBall(currentPlayer);
    g_pocketHistory.push_back({ b->id, currentPlayer, playerWasOn8 });

    // 1. Mark as pocketed to prevent re-entry from this or other functions
    b->isPocketed = true;
    b->vx = b->vy = 0.0f;

    // 2. Play sound
    if (!g_soundEffectsMuted) {
        PlayGameSound(IDR_WAV_POCKET);
        //std::thread([](const TCHAR* soundName) { PlaySound(soundName, NULL, SND_FILENAME | SND_NODEFAULT); }, TEXT("pocket.wav")).detach();
    }

    // *** NEW FIX: Handle Cue Ball Respawn Logic ***
    if (b->id == 0) { // Cue ball pocketed
        RespawnCueBall(false); // Respawn anywhere on table (not restricted to headstring)
        // Optional: Uncomment to enforce foul in Versus modes
        // if (!g_isPracticeMode) { foulCommitted = true; }
        return; // Prevent further processing for cue ball
    }
    // *** END NEW FIX ***

    // 3. Update game logic (scores, counts) - *ONCE*
    if (currentGameType == GameType::STRAIGHT_POOL) {
        if (b->id > 0 && b->id <= 15) {
            if (currentPlayer == 1) player1StraightPoolScore++;
            else if (!g_isPracticeMode) player2StraightPoolScore++;

            ballsOnTableCount--; // Decrement count *ONCE*
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (b->id == 8) lastEightBallPocketIndex = p;

        if (player1Info.assignedType == BallType::NONE && (b->type == BallType::SOLID || b->type == BallType::STRIPE)) {
            AssignPlayerBallTypes(b->type, true);
        }
        else if (b->id != 0 && b->id != 8) {
            // [+] FIX: Use the SHOOTER's assignedType (not player1Info) to
            // decide who gets credit. Previously the code checked the ball's
            // type against player1Info.assignedType, which meant that if P2
            // pocketed a SOLID (P1's type) via cheat, P1's count was wrongly
            // incremented. Over many cheats this could push P1's count to 7+,
            // making P1 incorrectly "on 8-ball" — and the next legal shot
            // (hitting a solid, not the 8) would fire a false "must hit 8
            // first" foul.
            PlayerInfo& shooterCheat = (currentPlayer == 1) ? player1Info : player2Info;
            if (shooterCheat.assignedType != BallType::NONE &&
                b->type == shooterCheat.assignedType) {
                shooterCheat.ballsPocketedCount++;
            }
            // If the pocketed ball is the opponent's type, no count is
            // incremented (pocketing the opponent's ball in 8-Ball does
            // not credit either player).
        }

        if (b->id != 0) ballsOnTableCount--; // Decrement count *ONCE*
    }
    else if (currentGameType == GameType::NINE_BALL) {
        if (b->id != 0) ballsOnTableCount--; // Decrement count *ONCE*
    }

    // 4. Check Post-Pocketing Game State (Win/Re-rack)
    if (g_isPracticeMode) {
        // [+] FIX: Sync target if you cheat-drop a ball in Practice Mode
        if (currentGameType == GameType::NINE_BALL) UpdateLowestBall();

        if (ballsOnTableCount == 0) ReRackPracticeMode();
        else currentGameState = PLAYER1_TURN; // Always P1 turn in practice
    }
    else if (currentGameType == GameType::STRAIGHT_POOL) {
        CheckGameOverConditions(false, false); // Check for win
        // Glitch #2 Fix: Call user's re-rack function if 1 ball or 0 balls left
        if (currentGameState != GAME_OVER && ballsOnTableCount <= 1) {
            ReRackStraightPool(); // Calls your existing function
        }
        else if (currentGameState != GAME_OVER) {
            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
            if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (b->id == 8) {
            // Dropped the 8-ball, check win/loss
            int shooterId = currentPlayer;
            int opponentId = (currentPlayer == 1) ? 2 : 1;
            int called = (shooterId == 1) ? calledPocketP1 : calledPocketP2;
            PlayerInfo& shooterInfo = (shooterId == 1) ? player1Info : player2Info;
            bool clearedGroup = (shooterInfo.assignedType != BallType::NONE && shooterInfo.ballsPocketedCount >= 7);
            bool isLegalWinCheat = clearedGroup && (called != -1) && (called == p);

            if (isLegalWinCheat) FinalizeGame(shooterId, opponentId, L"(Cheat Mode)");
            else FinalizeGame(opponentId, shooterId, L"(Cheat Mode - Illegal 8-Ball)");
        }
        else if (IsPlayerOnEightBall(currentPlayer)) {
            CheckAndTransitionToPocketChoice(currentPlayer);
        }
        else {
            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
            if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
        }
    }
    else if (currentGameType == GameType::NINE_BALL) {
        UpdateLowestBall();
        if (b->id == 9) {
            FinalizeGame(currentPlayer, (currentPlayer == 1) ? 2 : 1, L"(Cheat Mode 9-Ball)");
        }
        else {
            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
            if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
        }
    }

    // [+] FIX: After any cheat-drop, rebuild both players' group counts from
    // the actual table state for 8-Ball mode. This is a safety net for the
    // count-increment logic above (and for any future changes) — it ensures
    // ballsPocketedCount always matches the real pocketed balls, preventing
    // the "wrong player on 8-ball" scenario that causes false fouls on the
    // shooter's next legal hit.
    if (currentGameType == GameType::EIGHT_BALL_MODE &&
        player1Info.assignedType != BallType::NONE) {
        RecountEightBallGroupProgressFromTable();
    }
}

// ---- ReRackStraightPool (source line 2114) ----
void ReRackStraightPool() {
    // --- Define Rack and Spot Positions ---
    float spacingX = BALL_RADIUS * 2.0f * 0.866f;
    float spacingY = BALL_RADIUS * 2.0f * 1.0f;
    D2D1_POINT_2F rackPositions[15]; // Positions 0 to 14
    int rackIndex = 0;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col <= row; ++col) {
            if (rackIndex >= 15) break;
            float x = RACK_POS_X + row * spacingX;
            float y = RACK_POS_Y + (col - row / 2.0f) * spacingY;
            rackPositions[rackIndex++] = D2D1::Point2F(x, y);
        }
    }
    const D2D1_POINT_2F headSpot = rackPositions[0]; // Apex position
    const float collisionThresholdSq = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f); // Squared distance for overlap check

    // --- Find the last object ball and the cue ball ---
    Ball* lastBall = nullptr;
    Ball* cueBall = GetCueBall(); // Get cue ball pointer

    for (Ball& b : balls) {
        if (b.id != 0 && !b.isPocketed) {
            lastBall = &b;
            break; // Found the single remaining object ball
        }
    }

    if (!cueBall) return; // Critical safety check

    bool lastBallMoved = false;
    bool cueBallMoved = false;

    // --- Edge Case 1: Check if lastBall interferes with the rack area (spots 1-14) ---
    // If lastBall is nullptr (all 15 balls pocketed), we skip this.
    if (lastBall) {
        for (int i = 1; i <= 14; ++i) { // Check spots where balls will be placed
            if (GetDistanceSq(lastBall->x, lastBall->y, rackPositions[i].x, rackPositions[i].y) < collisionThresholdSq) {
                // Obstruction found! Move lastBall to the headSpot.
                lastBall->x = headSpot.x;
                lastBall->y = headSpot.y;
                lastBall->vx = 0;
                lastBall->vy = 0;
                lastBallMoved = true;
                break; // No need to check further spots for lastBall
            }
        }
    }

    // --- Edge Case 2: Check if cueBall interferes with ANY rack spot (0-14) ---
    bool cueObstructs = false;
    for (int i = 0; i <= 14; ++i) { // Check ALL spots including the head spot
        if (GetDistanceSq(cueBall->x, cueBall->y, rackPositions[i].x, rackPositions[i].y) < collisionThresholdSq) {
            cueObstructs = true;
            break;
        }
    }

    if (cueObstructs) {
        // Cue ball obstructs. Move it behind the headstring (kitchen) and give ball-in-hand.
        float targetX = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.5f;
        float targetY = TABLE_TOP + TABLE_HEIGHT / 2.0f;
        int attempts = 0;
        bool positionFound = false;

        // Check against lastBall's potential new position as well
        while (attempts < 50) {
            // Check overlap with lastBall only (if it exists)
            bool overlapsLastBall = lastBall ? (GetDistanceSq(targetX, targetY, lastBall->x, lastBall->y) < collisionThresholdSq) : false;

            if (!overlapsLastBall && targetX < HEADSTRING_X - BALL_RADIUS) // Ensure it's behind headstring
            {
                positionFound = true;
                break;
            }
            // Try nudging
            targetX += (static_cast<float>(rand() % 100 - 50) / 100.0f) * BALL_RADIUS * 1.5f;
            targetY += (static_cast<float>(rand() % 100 - 50) / 100.0f) * BALL_RADIUS * 1.5f;
            // Clamp within kitchen bounds
            targetX = std::max(TABLE_LEFT + BALL_RADIUS, std::min(targetX, HEADSTRING_X - BALL_RADIUS));
            targetY = std::max(TABLE_TOP + BALL_RADIUS, std::min(targetY, TABLE_BOTTOM - BALL_RADIUS));
            attempts++;
        }
        // Fallback if nudging fails
        if (!positionFound) {
            targetX = TABLE_LEFT + BALL_RADIUS * 2.0f;
            targetY = RACK_POS_Y;
        }

        cueBall->x = targetX;
        cueBall->y = targetY;
        cueBall->vx = 0;
        cueBall->vy = 0;
        cueBallMoved = true;

        // Set state to Ball-in-Hand for the current player
        if (currentPlayer == 1) {
            currentGameState = BALL_IN_HAND_P1;
            aiTurnPending = false;
        }
        else { // Player 2
            currentGameState = BALL_IN_HAND_P2;
            aiTurnPending = isPlayer2AI; // Trigger AI placement if needed
        }
    }

    // --- Place the 14 (or 15) pocketed balls back in the rack ---
    // Place them in spots 1 to 14, leaving the headSpot (index 0) open,
    // unless lastBall was moved there. If lastBall == nullptr, place all 15.
    int placedCount = 0;
    int maxToPlace = (lastBall == nullptr) ? 15 : 14;

    for (Ball& b : balls) {
        if (b.id != 0 && b.isPocketed && (&b != lastBall) && placedCount < maxToPlace) {
            // If 15 balls, start placing from index 0 (headSpot). If 14 balls, start from index 1.
            int targetRackIndex = (lastBall == nullptr) ? placedCount : placedCount + 1;

            b.x = rackPositions[targetRackIndex].x;
            b.y = rackPositions[targetRackIndex].y;
            b.vx = 0;
            b.vy = 0;
            b.isPocketed = false;
            placedCount++;
        }
    }
    ballsOnTableCount = 15; // Reset count to 15

    // [+] NEW: Clear history because balls are back on table.
    // You cannot "undo" a ball that has been officially re-racked.
    g_pocketHistory.clear();
    //g_debugActionLock.store(false);

    // --- Set Game State for Continued Play (unless cue was moved) ---
    if (!cueBallMoved) {
        // If cue ball wasn't moved, the current player continues their turn normally.
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }
    // Else: State was already set to BALL_IN_HAND above.

    // --- Play Re-Rack Sound ---
    if (!g_soundEffectsMuted) {
        PlayGameSound(IDR_WAV_RACK);
        //PlaySound(TEXT("rack.wav"), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    }
}

// ---- IsWrongTargetForCurrentPlayer (source line 1657) ----
bool IsWrongTargetForCurrentPlayer(const Ball* ball) {
    if (currentGameType == GameType::STRAIGHT_POOL) {
        return false; // In Straight Pool, any numbered ball is a valid target
    }

    if (currentGameType == GameType::NINE_BALL) {
        if (!ball) return false;
        if (isPushOutShot) return false; // On a push-out, any ball (or no ball) is a valid target
        // Otherwise, must hit the lowest ball
        return (ball->id != lowestBallOnTable);
    }

    // --- 8-Ball Logic ---
    // if (currentGameType == GameType::EIGHT_BALL_MODE)

    // Original 8-Ball logic
    if (!ball) return false;
    if (ball->id == 8) {
        // Hitting 8-ball is only legal if the player is on the 8-ball
        PlayerInfo& playerInfo = (currentPlayer == 1) ? player1Info : player2Info;
        return !(playerInfo.assignedType != BallType::NONE && playerInfo.ballsPocketedCount >= 7);
    }
    // Check against assigned types
    if (currentPlayer == 1 && player1Info.assignedType != BallType::NONE)
        return ball->type != player1Info.assignedType;
    if (currentPlayer == 2 && player2Info.assignedType != BallType::NONE)
        return ball->type != player2Info.assignedType;

    // If table is open (no assigned types), any ball except 8 is okay.
    return false;
}
