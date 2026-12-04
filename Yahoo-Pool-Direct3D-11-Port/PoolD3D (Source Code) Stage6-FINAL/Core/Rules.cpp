// =============================================================================
//  Rules.cpp - ported from the original game-flow functions.  Bodies are kept as close to
//  the original text as possible (same variable names, same order of checks); only the
//  outside-world calls (sound, SaveSettings, NetSendStateSync) go through IGameEvents.
// =============================================================================
#include "Rules.h"
#include "Geometry2D.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>

namespace pool {

Rules::Rules(GameModel& model)
    : m_(model)
#define POOL_INIT_REF(T, N) , N(model.N)
    POOL_RULES_FIELDS(POOL_INIT_REF)
#undef POOL_INIT_REF
{}

// =============================================================================
//  ProcessShotResults - called once all balls have stopped
// =============================================================================
void Rules::ProcessShotResults() {
    foulDisplayCounter = 0;
    shootAgainDisplayCounter = 0;
    comboShotDisplayCounter = 0;

    bool cueBallPocketedThisTurn = false;
    bool eightBallPocketedThisTurn = false;
    bool nineBallPocketedThisTurn = false;
    bool playerContinuesTurn = false;
    int numberedBallsPocketedThisTurn = 0;

    for (int id : pocketedThisTurn) {
        Ball* b = GetBallById(id);
        if (currentGameType == GameType::NINE_BALL && b && b->id == 9) nineBallPocketedThisTurn = true;
        if (!b) continue;

        if (b->id == 0) {
            cueBallPocketedThisTurn = true;
        }
        else if (b->id == 8 && currentGameType == GameType::EIGHT_BALL_MODE) {
            eightBallPocketedThisTurn = true;
        }

        if (b->id > 0 && b->id <= 15) {
            numberedBallsPocketedThisTurn++;
            if (currentGameType != GameType::NINE_BALL || g_isPracticeMode) ballsOnTableCount--;

            if (currentGameType == STRAIGHT_POOL) {
                if (currentPlayer == 1) player1StraightPoolScore++;
                else if (!g_isPracticeMode) player2StraightPoolScore++;       // no P2 score in practice
                playerContinuesTurn = true;
            }
            else if (currentGameType == GameType::EIGHT_BALL_MODE) {
                PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;
                if (shootingPlayer.assignedType != BallType::NONE && b->id != 8 && b->type == shootingPlayer.assignedType) {
                    playerContinuesTurn = true;                               // own ball pocketed
                }
            }
            else if (currentGameType == GameType::NINE_BALL) {
                if (b->id != 9) playerContinuesTurn = true;                   // any ball except the 9
            }
        }
    }

    if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType != BallType::NONE) {
        RecountEightBallGroupProgressFromTable();
    }

    // ---------------- practice mode: no fouls, no turns ----------------
    if (g_isPracticeMode) {
        PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;
        for (int id : pocketedThisTurn) {
            Ball* b = GetBallById(id);
            if (b && b->id != 0 && b->id != 8) {
                if (shootingPlayer.assignedType == BallType::NONE) AssignPlayerBallTypes(b->type, true);
            }
        }
        PlayerInfo& otherPlayer = (currentPlayer == 1) ? player2Info : player1Info;
        if (otherPlayer.assignedType == BallType::NONE && shootingPlayer.assignedType != BallType::NONE) {
            otherPlayer.assignedType = (shootingPlayer.assignedType == BallType::SOLID) ? BallType::STRIPE : BallType::SOLID;
        }
        if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType != BallType::NONE) {
            RecountEightBallGroupProgressFromTable();
        }
        if (currentGameType == GameType::NINE_BALL) UpdateLowestBall();

        foulDisplayCounter = 0;
        shootAgainDisplayCounter = 0;
        comboShotDisplayCounter = 0;
        consecutivePocketShotStreak = 0;

        if (ballsOnTableCount == 0) {
            player1Info.assignedType = BallType::NONE; player1Info.ballsPocketedCount = 0;
            player2Info.assignedType = BallType::NONE; player2Info.ballsPocketedCount = 0;
            ReRackPracticeMode();
        }
        else if (cueBallPocketedThisTurn) {
            RespawnCueBall(false);
        }
        else {
            currentGameState = PLAYER1_TURN;
        }
        pocketedThisTurn.clear();
        return;
    }

    // HUD "SHOOT AGAIN!" / "COMBO SHOT!" animation bookkeeping
    auto StartPocketHudAnimation = [&]() {
        if (g_isPracticeMode || numberedBallsPocketedThisTurn <= 0) return;
        int ownGroupPocketedThisShot = 0;
        if (currentGameType == GameType::EIGHT_BALL_MODE) {
            PlayerInfo& shooterInfo = (currentPlayer == 1) ? player1Info : player2Info;
            if (shooterInfo.assignedType != BallType::NONE) {
                for (int id : pocketedThisTurn) {
                    Ball* b = GetBallById(id);
                    if (b && b->id > 0 && b->id != 8 && b->type == shooterInfo.assignedType) ownGroupPocketedThisShot++;
                }
            } else {
                for (int id : pocketedThisTurn) {
                    Ball* b = GetBallById(id);
                    if (b && b->id > 0 && b->id != 8) ownGroupPocketedThisShot++;
                }
            }
        }
        else if (currentGameType == GameType::NINE_BALL) {
            for (int id : pocketedThisTurn) {
                Ball* b = GetBallById(id);
                if (b && b->id > 0 && b->id != 0) ownGroupPocketedThisShot++;
            }
        }
        else {                                                                   // STRAIGHT_POOL
            for (int id : pocketedThisTurn) {
                Ball* b = GetBallById(id);
                if (b && b->id > 0) ownGroupPocketedThisShot++;
            }
        }
        if (ownGroupPocketedThisShot <= 0) {
            consecutivePocketShotStreak = 0; comboShotDisplayCounter = 0; shootAgainDisplayCounter = 0;
            return;
        }
        consecutivePocketShotStreak++;
        if (ownGroupPocketedThisShot >= 2 || consecutivePocketShotStreak >= 2) {
            comboShotDisplayCounter = HUD_TEXT_ANIMATION_FRAMES; shootAgainDisplayCounter = 0;
        } else {
            shootAgainDisplayCounter = HUD_TEXT_ANIMATION_FRAMES; comboShotDisplayCounter = 0;
        }
    };

    // ---------------- foul detection ----------------
    bool turnFoul = false;
    if (cueBallPocketedThisTurn) {
        turnFoul = true;
    }
    else if (isPushOutShot) {
        turnFoul = false;
        isPushOutShot = false;                                                   // the push-out has been taken
    }
    else {
        Ball* firstHit = GetBallById(firstHitBallIdThisShot);
        if (!firstHit) {
            turnFoul = true;                                                     // hitting nothing is a foul
        }
        else if (currentGameType == GameType::EIGHT_BALL_MODE) {
            PlayerInfo& shootingPlayer = (currentPlayer == 1) ? player1Info : player2Info;
            if (shootingPlayer.assignedType != BallType::NONE) {
                bool firstHitIsValidObject = (firstHit != nullptr && firstHit->id > 0 && firstHit->id != 0 && !firstHit->isPocketed);
                if (firstHitIsValidObject) {
                    int pocketedThisShotOfShootersGroup = 0;
                    for (int id : pocketedThisTurn) {
                        Ball* pocketedBall = GetBallById(id);
                        if (pocketedBall && pocketedBall->id > 0 && pocketedBall->id != 8 && pocketedBall->type == shootingPlayer.assignedType)
                            ++pocketedThisShotOfShootersGroup;
                    }
                    int shootersGroupCountBeforeShot = std::max(0, shootingPlayer.ballsPocketedCount - pocketedThisShotOfShootersGroup);
                    bool wasOnEightBall = (shootingPlayer.assignedType != BallType::NONE && shootersGroupCountBeforeShot >= 7);
                    if (wasOnEightBall) {
                        if (firstHit->id != 8) turnFoul = true;                  // must hit the 8 first when on it
                    } else {
                        if (firstHit->type != shootingPlayer.assignedType && firstHit->id != 8) turnFoul = true;
                        else if (firstHit->id == 8) turnFoul = true;             // 8 first when not on it
                    }
                }
            }
        }
        else if (currentGameType == GameType::NINE_BALL) {
            if (firstHit->id != lowestBallOnTable) {
                turnFoul = true;                                                 // must hit the lowest ball first
            }
            else if (!railHitAfterContact && numberedBallsPocketedThisTurn == 0 && !nineBallPocketedThisTurn) {
                turnFoul = true;                                                 // legal hit, no pocket and no rail
            }
        }
    }
    foulCommitted = turnFoul;

    // ---------------- game-over checks ----------------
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

    bool straightPoolNeedsRerack = (currentGameType == GameType::STRAIGHT_POOL && ballsOnTableCount <= 1);

    // ---------------- who plays next ----------------
    if (foulCommitted) {
        if (turnFoul && !g_isPracticeMode) {
            foulDisplayCounter = HUD_TEXT_ANIMATION_FRAMES;
            shootAgainDisplayCounter = 0;
            comboShotDisplayCounter = 0;
            consecutivePocketShotStreak = 0;
            if (cueBallPocketedThisTurn) g_scratchDisplayCounter = HUD_TEXT_ANIMATION_FRAMES;
        }
        if (turnFoul && foulDisplayCounter <= 0) foulDisplayCounter = 120;
        Sound(GameSound::Foul);

        if (currentGameType == GameType::NINE_BALL) {
            if (currentPlayer == 1) player1ConsecutiveFouls++;
            else player2ConsecutiveFouls++;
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
        if (straightPoolNeedsRerack) {
            ReRackStraightPool();
            RespawnCueBall(false);
        } else {
            RespawnCueBall(false);                                               // ball in hand anywhere
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType == BallType::NONE && numberedBallsPocketedThisTurn > 0) {
        // table was open: first legally pocketed ball assigns the groups
        BallType firstType = BallType::NONE;
        for (int id : pocketedThisTurn) {
            Ball* b = GetBallById(id);
            if (b && b->id > 0 && b->id != 8) {
                firstType = (b->id < 8) ? BallType::SOLID : BallType::STRIPE;
                break;
            }
        }
        if (firstType != BallType::NONE) {
            AssignPlayerBallTypes(firstType, false);
            RecountEightBallGroupProgressFromTable();
        }
        playerContinuesTurn = true;
        StartPocketHudAnimation();
        CheckAndTransitionToPocketChoice(currentPlayer);
    }
    else if (straightPoolNeedsRerack) {
        StartPocketHudAnimation();
        ReRackStraightPool();
    }
    else if (playerContinuesTurn) {
        if (currentPlayer == 1) player1ConsecutiveFouls = 0;
        else player2ConsecutiveFouls = 0;

        if (isOpeningBreakShot && currentGameType == GameType::NINE_BALL) {
            isPushOutAvailable = true;                                           // opponent gets the push-out option
            SwitchTurns();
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
            else {                                                               // Straight Pool
                currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
                if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
            }
        }
    }
    else {                                                                       // missed shot
        if (isOpeningBreakShot && currentGameType == GameType::NINE_BALL) isPushOutAvailable = true;
        consecutivePocketShotStreak = 0;
        comboShotDisplayCounter = 0;
        shootAgainDisplayCounter = 0;
        SwitchTurns();
    }

    if (isOpeningBreakShot) isOpeningBreakShot = false;                          // consume the break flag
    pocketedThisTurn.clear();

    if (gameMode == NETWORK_PLAY && m_ev) m_ev->OnShotResolved();                // was NetSendStateSync()

    g_lastShotTrails = g_tempShotTrails;                                         // keep the finished shot's trails
    g_tempShotTrails.clear();
}

// =============================================================================
//  Ball groups
// =============================================================================
bool Rules::AssignPlayerBallTypes(BallType firstPocketedType, bool creditShooter) {
    if (firstPocketedType != SOLID && firstPocketedType != STRIPE) return false;
    if (currentPlayer == 1) {
        player1Info.assignedType = firstPocketedType;
        player2Info.assignedType = (firstPocketedType == SOLID) ? STRIPE : SOLID;
    } else {
        player2Info.assignedType = firstPocketedType;
        player1Info.assignedType = (firstPocketedType == SOLID) ? STRIPE : SOLID;
    }
    if (creditShooter) {
        if (currentPlayer == 1) ++player1Info.ballsPocketedCount;
        else ++player2Info.ballsPocketedCount;
    }
    return true;
}

void Rules::RecountEightBallGroupProgressFromTable() {
    if (currentGameType != GameType::EIGHT_BALL_MODE) return;
    if (player1Info.assignedType == BallType::NONE || player2Info.assignedType == BallType::NONE) return;
    player1Info.ballsPocketedCount = 0;
    player2Info.ballsPocketedCount = 0;
    for (const Ball& b : balls) {
        if (!b.isPocketed) continue;
        if (b.id == 0 || b.id == 8) continue;
        if (b.type == player1Info.assignedType) ++player1Info.ballsPocketedCount;
        else if (b.type == player2Info.assignedType) ++player2Info.ballsPocketedCount;
    }
}

// =============================================================================
//  Game over
// =============================================================================
void Rules::FinalizeGame(int winner, int /*loser*/, const std::wstring& reason) {
    PlayerInfo& winnerInfo = (winner == 1) ? player1Info : player2Info;
    gameOverMessage = winnerInfo.name + L" Wins! " + reason;

    if (gameMode == HUMAN_VS_AI) Sound(winner == 1 ? GameSound::Won : GameSound::Loss);
    else Sound(GameSound::Won);

    if (!g_isDemoMode) {
        if (gameMode == HUMAN_VS_AI) {
            if (winner == 1) g_stats.p1_wins++;
            else { g_stats.ai_wins++; g_stats.p1_losses++; }
        } else {
            g_stats.human_vs_human_games++;
        }
        if (m_ev) m_ev->OnStatsChanged();                                        // was SaveSettings()
    }
    currentGameState = GAME_OVER;
}

void Rules::CheckGameOverConditions(bool eightBallPocketed, bool cueBallPocketed) {
    if (g_isPracticeMode) return;                                                // no game over in practice

    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (!eightBallPocketed) return;
        int shooterId = currentPlayer;
        int opponentId = (currentPlayer == 1) ? 2 : 1;
        PlayerInfo& shooterInfo = (shooterId == 1) ? player1Info : player2Info;

        if (player1Info.assignedType == BallType::NONE) {                        // 8 on the break: re-spot it
            Ball* b = GetBallById(8);
            if (b) { b->isPocketed = false; b->x = RACK_POS_X; b->y = RACK_POS_Y; b->vx = b->vy = 0; }
            return;
        }

        int calledPocket = (shooterId == 1) ? calledPocketP1 : calledPocketP2;
        int actualPocket = lastEightBallPocketIndex;
        int ballsNeeded = 7;

        int pocketedThisShotOfShootersGroup = 0;
        for (int id : pocketedThisTurn) {
            Ball* pocketedBall = GetBallById(id);
            if (pocketedBall && pocketedBall->id > 0 && pocketedBall->id != 8 && pocketedBall->type == shooterInfo.assignedType)
                ++pocketedThisShotOfShootersGroup;
        }
        int shootersGroupCountBeforeShot = std::max(0, shooterInfo.ballsPocketedCount - pocketedThisShotOfShootersGroup);
        bool clearedGroupBeforeShot = (shootersGroupCountBeforeShot >= ballsNeeded);

        bool isLegalWin = clearedGroupBeforeShot && (calledPocket != -1) && (calledPocket == actualPocket) && (!cueBallPocketed);

        std::wstring reason = L"";
        if (cueBallPocketed) reason = L"(Scratched on 8-Ball)";
        else if (!clearedGroupBeforeShot) reason = L"(8-Ball Pocketed Early)";
        else if (calledPocket == -1) reason = L"(Pocket Not Called)";
        else if (calledPocket != actualPocket) reason = L"(8-Ball in Wrong Pocket)";

        if (isLegalWin) FinalizeGame(shooterId, opponentId, L"");
        else FinalizeGame(opponentId, shooterId, reason);
    }
    else if (currentGameType == GameType::NINE_BALL) {
        if (!eightBallPocketed) return;                                          // (flag means "9-ball pocketed" here)
        if (foulCommitted) {
            RespawnBall(9);                                                      // fouled 9: re-spot
        } else {
            int shooterId = currentPlayer;
            int opponentId = (currentPlayer == 1) ? 2 : 1;
            FinalizeGame(shooterId, opponentId, L"Pocketed the 9-Ball");
        }
    }
    else if (currentGameType == STRAIGHT_POOL) {
        if (player1StraightPoolScore >= targetScoreStraightPool) FinalizeGame(1, 2, L"Reached Target Score");
        else if (player2StraightPoolScore >= targetScoreStraightPool) FinalizeGame(2, 1, L"Reached Target Score");
    }
}

// =============================================================================
//  Turn flow
// =============================================================================
void Rules::SwitchTurns() {
    currentPlayer = (currentPlayer == 1) ? 2 : 1;
    isAiming = false;
    shotPower = 0.0f;
    currentlyHoveredPocket = -1;
    firstHitBallIdThisShot = -1;
    cueHitObjectBallThisShot = false;
    railHitAfterContact = false;
    calledPocketP1 = -1;
    calledPocketP2 = -1;
    pocketCallMessage.clear();

    if (foulCommitted) {
        if (currentPlayer == 1) { currentGameState = BALL_IN_HAND_P1; aiTurnPending = false; }
        else { currentGameState = BALL_IN_HAND_P2; aiTurnPending = isPlayer2AI; }
        foulCommitted = false;                                                   // consume the foul flag
        return;
    }

    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        CheckAndTransitionToPocketChoice(currentPlayer);
    }
    else if (currentGameType == GameType::NINE_BALL) {
        UpdateLowestBall();
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }
    else {                                                                       // STRAIGHT_POOL
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }
}

void Rules::CheckAndTransitionToPocketChoice(int playerID) {
    bool needsToCall = IsPlayerOnEightBall(playerID);
    if (needsToCall) {
        if (playerID == 1) {
            if (g_isDemoMode) { currentGameState = AI_THINKING; aiTurnPending = true; }
            else {
                currentGameState = CHOOSING_POCKET_P1;
                pocketCallMessage = player1Info.name + L": Choose a pocket for the 8-Ball...";
                if (calledPocketP1 == -1) calledPocketP1 = 2;                    // default: bottom-right
            }
        } else {
            if (isPlayer2AI || g_isDemoMode) { currentGameState = AI_THINKING; aiTurnPending = true; }
            else {
                currentGameState = CHOOSING_POCKET_P2;
                pocketCallMessage = player2Info.name + L": Choose a pocket for the 8-Ball...";
                if (calledPocketP2 == -1) calledPocketP2 = 2;
            }
        }
    } else {
        pocketCallMessage = L"";
        currentGameState = (playerID == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if ((playerID == 2 && isPlayer2AI) || g_isDemoMode) aiTurnPending = true;
    }
}

bool Rules::IsWrongTargetForCurrentPlayer(const Ball* ball) const {
    if (currentGameType == GameType::STRAIGHT_POOL) return false;                // any numbered ball is valid
    if (currentGameType == GameType::NINE_BALL) {
        if (!ball) return false;
        if (isPushOutShot) return false;
        return (ball->id != lowestBallOnTable);
    }
    if (!ball) return false;
    if (ball->id == 8) {
        const PlayerInfo& playerInfo = (currentPlayer == 1) ? player1Info : player2Info;
        return !(playerInfo.assignedType != BallType::NONE && playerInfo.ballsPocketedCount >= 7);
    }
    if (currentPlayer == 1 && player1Info.assignedType != BallType::NONE) return ball->type != player1Info.assignedType;
    if (currentPlayer == 2 && player2Info.assignedType != BallType::NONE) return ball->type != player2Info.assignedType;
    return false;                                                                // open table
}

// =============================================================================
//  Re-spotting and re-racking
// =============================================================================
void Rules::RespawnBall(int ballId) {
    Ball* ballToRespawn = GetBallById(ballId);
    if (!ballToRespawn || !ballToRespawn->isPocketed) return;

    float targetX = RACK_POS_X, targetY = RACK_POS_Y;
    int attempts = 0;
    bool positionFound = false;
    const float collisionThresholdSq = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f);
    while (attempts < 50) {
        positionFound = true;
        for (Ball& b : balls) {
            if (b.id != ballId && !b.isPocketed) {
                if (GetDistanceSq(targetX, targetY, b.x, b.y) < collisionThresholdSq) { positionFound = false; break; }
            }
        }
        if (positionFound) break;
        targetY += BALL_RADIUS * 0.5f;
        if (targetY > TABLE_BOTTOM - BALL_RADIUS) targetY = RACK_POS_Y - BALL_RADIUS * 2.0f;
        attempts++;
    }
    ballToRespawn->x = targetX; ballToRespawn->y = targetY;
    ballToRespawn->vx = 0; ballToRespawn->vy = 0;
    ballToRespawn->isPocketed = false;
}

void Rules::ReRackStraightPool() {
    float spacingX = BALL_RADIUS * 2.0f * 0.866f;
    float spacingY = BALL_RADIUS * 2.0f * 1.0f;
    gfx::Vec2 rackPositions[15];
    int rackIndex = 0;
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col <= row; ++col) {
            if (rackIndex >= 15) break;
            rackPositions[rackIndex++] = gfx::Vec2(RACK_POS_X + row * spacingX, RACK_POS_Y + (col - row / 2.0f) * spacingY);
        }
    const gfx::Vec2 headSpot = rackPositions[0];
    const float collisionThresholdSq = (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f);

    Ball* lastBall = nullptr;
    Ball* cueBall = GetCueBall();
    for (Ball& b : balls) {
        if (b.id != 0 && !b.isPocketed) { lastBall = &b; break; }                // the single remaining object ball
    }
    if (!cueBall) return;

    bool lastBallMoved = false; (void)lastBallMoved;
    bool cueBallMoved = false;

    if (lastBall) {
        for (int i = 1; i <= 14; ++i) {
            if (GetDistanceSq(lastBall->x, lastBall->y, rackPositions[i].x, rackPositions[i].y) < collisionThresholdSq) {
                lastBall->x = headSpot.x; lastBall->y = headSpot.y;
                lastBall->vx = 0; lastBall->vy = 0;
                lastBallMoved = true;
                break;
            }
        }
    }

    bool cueObstructs = false;
    for (int i = 0; i <= 14; ++i) {
        if (GetDistanceSq(cueBall->x, cueBall->y, rackPositions[i].x, rackPositions[i].y) < collisionThresholdSq) { cueObstructs = true; break; }
    }
    if (cueObstructs) {
        float targetX = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.5f;
        float targetY = TABLE_TOP + TABLE_HEIGHT / 2.0f;
        int attempts = 0;
        bool positionFound = false;
        while (attempts < 50) {
            bool overlapsLastBall = lastBall ? (GetDistanceSq(targetX, targetY, lastBall->x, lastBall->y) < collisionThresholdSq) : false;
            if (!overlapsLastBall && targetX < HEADSTRING_X - BALL_RADIUS) { positionFound = true; break; }
            targetX += (static_cast<float>(std::rand() % 100 - 50) / 100.0f) * BALL_RADIUS * 1.5f;
            targetY += (static_cast<float>(std::rand() % 100 - 50) / 100.0f) * BALL_RADIUS * 1.5f;
            targetX = std::max(TABLE_LEFT + BALL_RADIUS, std::min(targetX, HEADSTRING_X - BALL_RADIUS));
            targetY = std::max(TABLE_TOP + BALL_RADIUS, std::min(targetY, TABLE_BOTTOM - BALL_RADIUS));
            attempts++;
        }
        if (!positionFound) { targetX = TABLE_LEFT + BALL_RADIUS * 2.0f; targetY = RACK_POS_Y; }
        cueBall->x = targetX; cueBall->y = targetY;
        cueBall->vx = 0; cueBall->vy = 0;
        cueBallMoved = true;
        if (currentPlayer == 1) { currentGameState = BALL_IN_HAND_P1; aiTurnPending = false; }
        else { currentGameState = BALL_IN_HAND_P2; aiTurnPending = isPlayer2AI; }
    }

    int placedCount = 0;
    int maxToPlace = (lastBall == nullptr) ? 15 : 14;
    for (Ball& b : balls) {
        if (b.id != 0 && b.isPocketed && (&b != lastBall) && placedCount < maxToPlace) {
            int targetRackIndex = (lastBall == nullptr) ? placedCount : placedCount + 1;
            b.x = rackPositions[targetRackIndex].x; b.y = rackPositions[targetRackIndex].y;
            b.vx = 0; b.vy = 0;
            b.isPocketed = false;
            placedCount++;
        }
    }
    ballsOnTableCount = 15;
    g_pocketHistory.clear();

    if (!cueBallMoved) {
        currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
        if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
    }
    Sound(GameSound::Rack);
}

void Rules::ReRackPracticeMode() {
    if (!g_isPracticeMode) return;
    std::vector<Ball*> objectBallsToRack;
    int ballsToRackCount = 0;
    if (currentGameType == GameType::NINE_BALL) ballsToRackCount = 9;
    else if (currentGameType == GameType::EIGHT_BALL_MODE) ballsToRackCount = 15;
    else if (currentGameType == GameType::STRAIGHT_POOL) ballsToRackCount = (ballsOnTableCount == 1) ? 14 : 15;   // 14.1 rules
    else ballsToRackCount = 15;
    ballsOnTableCount = ballsToRackCount;

    for (int id = 1; id <= ballsToRackCount; ++id) {
        Ball* b = GetBallById(id);
        if (b) objectBallsToRack.push_back(b);
    }

    float spacingX = BALL_RADIUS * 2.0f * 0.866f;
    float spacingY = BALL_RADIUS * 2.0f * 1.0f;

    if (currentGameType == GameType::NINE_BALL) {
        gfx::Vec2 rackPositions[9];
        rackPositions[0] = gfx::Vec2(RACK_POS_X, RACK_POS_Y);                                     // 1-ball (apex)
        rackPositions[1] = gfx::Vec2(RACK_POS_X + spacingX, RACK_POS_Y - spacingY / 2.0f);
        rackPositions[2] = gfx::Vec2(RACK_POS_X + spacingX, RACK_POS_Y + spacingY / 2.0f);
        rackPositions[3] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y - spacingY);
        rackPositions[4] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y);                     // 9-ball (centre)
        rackPositions[5] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y + spacingY);
        rackPositions[6] = gfx::Vec2(RACK_POS_X + 3 * spacingX, RACK_POS_Y - spacingY / 2.0f);
        rackPositions[7] = gfx::Vec2(RACK_POS_X + 3 * spacingX, RACK_POS_Y + spacingY / 2.0f);
        rackPositions[8] = gfx::Vec2(RACK_POS_X + 4 * spacingX, RACK_POS_Y);

        Ball* ball1 = GetBallById(1);
        Ball* ball9 = GetBallById(9);
        std::vector<Ball*> otherBalls;
        for (int id = 2; id <= 8; ++id) otherBalls.push_back(GetBallById(id));
        std::shuffle(otherBalls.begin(), otherBalls.end(), m_rng);

        ball1->x = rackPositions[0].x; ball1->y = rackPositions[0].y; ball1->vx = 0; ball1->vy = 0; ball1->isPocketed = false;
        ball9->x = rackPositions[4].x; ball9->y = rackPositions[4].y; ball9->vx = 0; ball9->vy = 0; ball9->isPocketed = false;
        int otherBallIdx = 0;
        for (int i = 1; i < 9; ++i) {
            if (i == 4) continue;
            Ball* b = otherBalls[otherBallIdx++];
            b->x = rackPositions[i].x; b->y = rackPositions[i].y; b->vx = 0; b->vy = 0; b->isPocketed = false;
        }
        ballsOnTableCount = 9;
    }
    else {
        gfx::Vec2 rackPositions[15];
        int rackIndex = 0;
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col <= row; ++col) {
                if (rackIndex >= 15) break;
                rackPositions[rackIndex++] = gfx::Vec2(RACK_POS_X + row * spacingX, RACK_POS_Y + (col - row / 2.0f) * spacingY);
            }
        std::shuffle(objectBallsToRack.begin(), objectBallsToRack.end(), m_rng);
        if (currentGameType == GameType::EIGHT_BALL_MODE) {                       // 8-ball goes in the centre of the third row
            int eightBallCurrentIndex = -1;
            for (size_t i = 0; i < objectBallsToRack.size(); ++i)
                if (objectBallsToRack[i]->id == 8) { eightBallCurrentIndex = (int)i; break; }
            if (eightBallCurrentIndex != -1 && eightBallCurrentIndex != 4) std::swap(objectBallsToRack[eightBallCurrentIndex], objectBallsToRack[4]);
        }
        for (int i = 0; i < ballsToRackCount && i < (int)objectBallsToRack.size(); ++i) {
            Ball* ballToPlace = objectBallsToRack[i];
            ballToPlace->x = rackPositions[i].x; ballToPlace->y = rackPositions[i].y;
            ballToPlace->vx = 0; ballToPlace->vy = 0; ballToPlace->isPocketed = false;
        }
        ballsOnTableCount = 15;
    }

    Ball* cueBall = GetCueBall();
    if (cueBall) {
        cueBall->isPocketed = false;
        RespawnCueBall(true);                                                    // cue ball in the kitchen
    }
    isOpeningBreakShot = true;
    if (currentGameType == GameType::NINE_BALL) lowestBallOnTable = 1;
    pocketedThisTurn.clear();
    currentGameState = PRE_BREAK_PLACEMENT;
    currentPlayer = 1;
    aiTurnPending = false;
    foulCommitted = false;
    foulDisplayCounter = 0;
    shootAgainDisplayCounter = 0;
    comboShotDisplayCounter = 0;
    consecutivePocketShotStreak = 0;
    Sound(GameSound::Rack);
}

// =============================================================================
//  Cheat mode (G key): drop a ball straight into pocket p
// =============================================================================
void Rules::HandleCheatDropPocket(Ball* b, int p) {
    if (!b || b->isPocketed) return;

    bool playerWasOn8 = IsPlayerOnEightBall(currentPlayer);
    g_pocketHistory.push_back({ b->id, currentPlayer, playerWasOn8 });
    b->isPocketed = true;
    b->vx = b->vy = 0.0f;
    Sound(GameSound::Pocket);

    if (b->id == 0) { RespawnCueBall(false); return; }

    if (currentGameType == GameType::STRAIGHT_POOL) {
        if (b->id > 0 && b->id <= 15) {
            if (currentPlayer == 1) player1StraightPoolScore++;
            else if (!g_isPracticeMode) player2StraightPoolScore++;
            ballsOnTableCount--;
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (b->id == 8) lastEightBallPocketIndex = p;
        if (player1Info.assignedType == BallType::NONE && (b->type == BallType::SOLID || b->type == BallType::STRIPE)) {
            AssignPlayerBallTypes(b->type, true);
        }
        else if (b->id != 0 && b->id != 8) {
            PlayerInfo& shooterCheat = (currentPlayer == 1) ? player1Info : player2Info;
            if (shooterCheat.assignedType != BallType::NONE && b->type == shooterCheat.assignedType) shooterCheat.ballsPocketedCount++;
        }
        if (b->id != 0) ballsOnTableCount--;
    }
    else if (currentGameType == GameType::NINE_BALL) {
        if (b->id != 0) ballsOnTableCount--;
    }

    if (g_isPracticeMode) {
        if (currentGameType == GameType::NINE_BALL) UpdateLowestBall();
        if (ballsOnTableCount == 0) ReRackPracticeMode();
        else currentGameState = PLAYER1_TURN;
    }
    else if (currentGameType == GameType::STRAIGHT_POOL) {
        CheckGameOverConditions(false, false);
        if (currentGameState != GAME_OVER && ballsOnTableCount <= 1) {
            ReRackStraightPool();
        } else if (currentGameState != GAME_OVER) {
            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
            if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
        }
    }
    else if (currentGameType == GameType::EIGHT_BALL_MODE) {
        if (b->id == 8) {
            int shooterId = currentPlayer;
            int opponentId = (currentPlayer == 1) ? 2 : 1;
            int calledP = (shooterId == 1) ? calledPocketP1 : calledPocketP2;
            PlayerInfo& shooterInfo = (shooterId == 1) ? player1Info : player2Info;
            bool clearedGroup = (shooterInfo.assignedType != BallType::NONE && shooterInfo.ballsPocketedCount >= 7);
            bool isLegalWinCheat = clearedGroup && (calledP != -1) && (calledP == p);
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
        } else {
            currentGameState = (currentPlayer == 1) ? PLAYER1_TURN : PLAYER2_TURN;
            if (currentPlayer == 2 && isPlayer2AI) aiTurnPending = true;
        }
    }

    if (currentGameType == GameType::EIGHT_BALL_MODE && player1Info.assignedType != BallType::NONE) {
        RecountEightBallGroupProgressFromTable();
    }
}

// =============================================================================
//  InitGame - new game: reset counters, rack the balls, decide who breaks
// =============================================================================
void Rules::InitGame(bool reseedRand) {
    bool wasPracticeMode = g_isPracticeMode;
    if (reseedRand) std::srand((unsigned int)std::time(nullptr));

    isOpeningBreakShot = true;
    aiPlannedShotDetails.isValid = false;
    aiIsDisplayingAim = false;
    aiAimDisplayFramesLeft = 0;
    pocketedThisTurn.clear();
    balls.clear();
    firstHitBallIdThisShot = -1;
    cueHitObjectBallThisShot = false;
    railHitAfterContact = false;
    g_lastShotTrails.clear();
    g_tempShotTrails.clear();

    player1Info.assignedType = BallType::NONE;
    player1Info.ballsPocketedCount = 0;
    player2Info.assignedType = BallType::NONE;
    player2Info.ballsPocketedCount = 0;
    player1StraightPoolScore = 0;
    player2StraightPoolScore = 0;
    ballsOnTableCount = 15;
    g_pocketHistory.clear();

    if (currentGameType == GameType::EIGHT_BALL_MODE) {
        lastEightBallPocketIndex = -1;
        calledPocketP1 = -1;
        calledPocketP2 = -1;
        pocketCallMessage = L"";
    }
    else if (currentGameType == GameType::NINE_BALL) {
        lowestBallOnTable = 1;
        player1ConsecutiveFouls = 0;
        player2ConsecutiveFouls = 0;
        isPushOutAvailable = false;
        isPushOutShot = false;
        ballsOnTableCount = 9;
    }

    balls.push_back({ 0, BallType::CUE_BALL, TABLE_LEFT + TABLE_WIDTH * 0.15f, RACK_POS_Y, 0, 0, GetBallColor(0), false, 0.0f, 0.0f });

    std::vector<Ball> objectBalls;
    float spacingX = BALL_RADIUS * 2.0f * 0.866f;
    float spacingY = BALL_RADIUS * 2.0f * 1.0f;

    if (currentGameType == GameType::NINE_BALL) {
        for (int i = 1; i <= 9; ++i) {
            BallType type = (i == 9) ? BallType::SOLID : ((i < 8) ? BallType::SOLID : BallType::STRIPE);
            if (i == 8) type = BallType::EIGHT_BALL;
            objectBalls.push_back({ i, type, 0, 0, 0, 0, GetBallColor(i), false, 0.0f, 0.0f });
        }
        gfx::Vec2 rackPositions[9];
        rackPositions[0] = gfx::Vec2(RACK_POS_X, RACK_POS_Y);
        rackPositions[1] = gfx::Vec2(RACK_POS_X + spacingX, RACK_POS_Y - spacingY / 2.0f);
        rackPositions[2] = gfx::Vec2(RACK_POS_X + spacingX, RACK_POS_Y + spacingY / 2.0f);
        rackPositions[3] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y - spacingY);
        rackPositions[4] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y);
        rackPositions[5] = gfx::Vec2(RACK_POS_X + 2 * spacingX, RACK_POS_Y + spacingY);
        rackPositions[6] = gfx::Vec2(RACK_POS_X + 3 * spacingX, RACK_POS_Y - spacingY / 2.0f);
        rackPositions[7] = gfx::Vec2(RACK_POS_X + 3 * spacingX, RACK_POS_Y + spacingY / 2.0f);
        rackPositions[8] = gfx::Vec2(RACK_POS_X + 4 * spacingX, RACK_POS_Y);

        Ball ball1 = objectBalls[0];
        Ball ball9 = objectBalls[8];
        objectBalls.erase(objectBalls.begin() + 8);
        objectBalls.erase(objectBalls.begin());
        std::shuffle(objectBalls.begin(), objectBalls.end(), m_rng);              // shuffle balls 2-8

        ball1.x = rackPositions[0].x; ball1.y = rackPositions[0].y;
        balls.push_back(ball1);
        ball9.x = rackPositions[4].x; ball9.y = rackPositions[4].y;
        balls.push_back(ball9);
        int otherBallIdx = 0;
        for (int i = 1; i < 9; ++i) {
            if (i == 4) continue;
            Ball& b = objectBalls[otherBallIdx++];
            b.x = rackPositions[i].x; b.y = rackPositions[i].y;
            balls.push_back(b);
        }
    }
    else {
        int numBallsToCreate = 15;
        if (currentGameType == GameType::STRAIGHT_POOL) ballsOnTableCount = 15;   // 14.1 continuous
        for (int i = 1; i <= numBallsToCreate; ++i) {
            BallType type = (i == 8) ? BallType::EIGHT_BALL : ((i < 8) ? BallType::SOLID : BallType::STRIPE);
            objectBalls.push_back({ i, type, 0, 0, 0, 0, GetBallColor(i), false, 0.0f, 0.0f });
        }
        gfx::Vec2 rackPositions[15];
        int rackIndex = 0;
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col <= row; ++col) {
                if (rackIndex >= 15) break;
                rackPositions[rackIndex++] = gfx::Vec2(RACK_POS_X + row * spacingX, RACK_POS_Y + (col - row / 2.0f) * spacingY);
            }
        std::shuffle(objectBalls.begin(), objectBalls.end(), m_rng);
        if (currentGameType == GameType::EIGHT_BALL_MODE) {                       // 8-ball in the middle of the third row
            int eightBallCurrentIndex = -1;
            for (size_t i = 0; i < objectBalls.size(); ++i)
                if (objectBalls[i].id == 8) { eightBallCurrentIndex = (int)i; break; }
            if (eightBallCurrentIndex != -1 && eightBallCurrentIndex != 4) std::swap(objectBalls[eightBallCurrentIndex], objectBalls[4]);
        }
        for (int i = 0; i < (int)objectBalls.size() && i < 15; ++i) {
            Ball& ballToPlace = objectBalls[i];
            ballToPlace.x = rackPositions[i].x; ballToPlace.y = rackPositions[i].y;
            balls.push_back(ballToPlace);
        }
    }

    // ---- who breaks ----
    if (gameMode == NETWORK_PLAY) {
        currentPlayer = (m_ev && m_ev->IsNetworkHost()) ? 1 : 2;
        currentGameState = PRE_BREAK_PLACEMENT;
        aiTurnPending = false;
    }
    else if (isPlayer2AI && !g_isPracticeMode) {
        switch (openingBreakMode) {
        case CPU_BREAK:  currentPlayer = 2; currentGameState = PRE_BREAK_PLACEMENT; aiTurnPending = true; break;
        case P1_BREAK:   currentPlayer = 1; currentGameState = PRE_BREAK_PLACEMENT; aiTurnPending = false; break;
        case FLIP_COIN_BREAK:
            if ((std::rand() % 2) == 0) { currentPlayer = 2; currentGameState = PRE_BREAK_PLACEMENT; aiTurnPending = true; }
            else { currentPlayer = 1; currentGameState = PRE_BREAK_PLACEMENT; aiTurnPending = false; }
            break;
        default:         currentPlayer = 2; currentGameState = PRE_BREAK_PLACEMENT; aiTurnPending = true; break;
        }
    }
    else {
        currentPlayer = 1;
        currentGameState = PRE_BREAK_PLACEMENT;
        aiTurnPending = false;
    }

    foulCommitted = false;
    foulDisplayCounter = 0;
    g_scratchDisplayCounter = 0;
    shootAgainDisplayCounter = 0;
    comboShotDisplayCounter = 0;
    consecutivePocketShotStreak = 0;
    gameOverMessage = L"";
    g_spinPopupLingerCounter = 0;
    g_lastShotTrails.clear();
    g_tempShotTrails.clear();
    shotPower = 0.0f; cueSpinX = 0.0f; cueSpinY = 0.0f;
    isAiming = false; isDraggingCueBall = false; isSettingEnglish = false;
    cueAngle = 0.0f;
    g_hasUndo = false;

    g_isPracticeMode = wasPracticeMode;
    if (g_isPracticeMode) {
        gameMode = HUMAN_VS_HUMAN;                                               // practice is always 1P
        isPlayer2AI = false;
        currentPlayer = 1;
        player1Info.name = g_player1Name;
        player2Info.name = L"";
        if (currentGameType == GameType::STRAIGHT_POOL) { player1StraightPoolScore = 0; player2StraightPoolScore = 0; }
        currentGameState = PRE_BREAK_PLACEMENT;
        aiTurnPending = false;
    }
    if (g_isDemoMode) aiTurnPending = true;
}

} // namespace pool
