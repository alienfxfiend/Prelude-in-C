#include "GameModel.h"
#include <algorithm>
#include <cstdlib>

namespace pool {

Ball* GameModel::GetBallById(int id) {
    for (size_t i = 0; i < balls.size(); ++i) if (balls[i].id == id) return &balls[i];
    return nullptr;
}
const Ball* GameModel::GetBallById(int id) const {
    for (size_t i = 0; i < balls.size(); ++i) if (balls[i].id == id) return &balls[i];
    return nullptr;
}

bool GameModel::AreBallsMoving() const {
    for (size_t i = 0; i < balls.size(); ++i)
        if (!balls[i].isPocketed && (balls[i].vx != 0 || balls[i].vy != 0)) return true;
    return false;
}

// Has the player pocketed all their balls and is now on the 8-ball?
bool GameModel::IsPlayerOnEightBall(int player) const {
    const PlayerInfo& playerInfo = (player == 1) ? player1Info : player2Info;
    if (playerInfo.assignedType != NONE && playerInfo.assignedType != EIGHT_BALL && playerInfo.ballsPocketedCount >= 7) {
        const Ball* eightBall = GetBallById(8);
        return (eightBall && !eightBall->isPocketed);
    }
    return false;
}

void GameModel::UpdateLowestBall() {
    for (int id = 1; id <= 9; ++id) {
        const Ball* b = GetBallById(id);
        if (b && !b->isPocketed) { lowestBallOnTable = id; return; }
    }
    lowestBallOnTable = 9;                                    // only the 9-ball is left
}

bool GameModel::IsValidCueBallPosition(float x, float y, bool checkHeadstring) const {
    float left = TABLE_LEFT + WOODEN_RAIL_THICKNESS + BALL_RADIUS;
    float right = TABLE_RIGHT - WOODEN_RAIL_THICKNESS - BALL_RADIUS;
    float top = TABLE_TOP + WOODEN_RAIL_THICKNESS + BALL_RADIUS;
    float bottom = TABLE_BOTTOM - WOODEN_RAIL_THICKNESS - BALL_RADIUS;
    if (x < left || x > right || y < top || y > bottom) return false;
    if (checkHeadstring && x >= HEADSTRING_X) return false;
    for (size_t i = 0; i < balls.size(); ++i) {
        if (balls[i].id != 0 && !balls[i].isPocketed) {
            float dx = x - balls[i].x, dy = y - balls[i].y;
            if (dx * dx + dy * dy < (BALL_RADIUS * 2.0f) * (BALL_RADIUS * 2.0f)) return false;
        }
    }
    return true;
}

void GameModel::RespawnCueBall(bool behindHeadstring) {
    Ball* cueBall = GetCueBall();
    if (!cueBall) return;
    float targetX, targetY;
    if (behindHeadstring) {
        targetX = TABLE_LEFT + (HEADSTRING_X - TABLE_LEFT) * 0.5f;
        targetY = TABLE_TOP + TABLE_HEIGHT / 2.0f;
    } else {
        targetX = TABLE_LEFT + TABLE_WIDTH / 2.0f;
        targetY = TABLE_TOP + TABLE_HEIGHT / 2.0f;
    }
    // if the spot is occupied, nudge until valid
    int attempts = 0;
    while (!IsValidCueBallPosition(targetX, targetY, behindHeadstring) && attempts < 100) {
        targetX += (static_cast<float>(std::rand() % 100 - 50) / 50.0f) * BALL_RADIUS;
        targetY += (static_cast<float>(std::rand() % 100 - 50) / 50.0f) * BALL_RADIUS;
        targetX = std::max(TABLE_LEFT + BALL_RADIUS, std::min(targetX, TABLE_RIGHT - BALL_RADIUS));
        targetY = std::max(TABLE_TOP + BALL_RADIUS, std::min(targetY, TABLE_BOTTOM - BALL_RADIUS));
        attempts++;
    }
    cueBall->x = targetX; cueBall->y = targetY;
    cueBall->vx = 0; cueBall->vy = 0;
    cueBall->isPocketed = false;

    if (currentPlayer == 1) {
        currentGameState = BALL_IN_HAND_P1;
        aiTurnPending = false;
    } else {
        currentGameState = BALL_IN_HAND_P2;
        if (isPlayer2AI) aiTurnPending = true;
    }
}

void GameModel::SaveStateForUndo() {
    g_undoBackup.balls = balls;
    g_undoBackup.gameState = currentGameState;
    g_undoBackup.currentPlayer = currentPlayer;
    g_undoBackup.p1Info = player1Info;
    g_undoBackup.p2Info = player2Info;
    g_undoBackup.p1ScoreStraight = player1StraightPoolScore;
    g_undoBackup.p2ScoreStraight = player2StraightPoolScore;
    g_undoBackup.ballsOnTable = ballsOnTableCount;
    g_undoBackup.lowestBall = lowestBallOnTable;
    g_undoBackup.p1Fouls = player1ConsecutiveFouls;
    g_undoBackup.p2Fouls = player2ConsecutiveFouls;
    g_undoBackup.pushOut = isPushOutAvailable;
    g_undoBackup.calledP1 = calledPocketP1;
    g_undoBackup.calledP2 = calledPocketP2;
    g_undoBackup.pocketMsg = pocketCallMessage;
    g_undoBackup.foul = foulCommitted;
    g_undoBackup.openingBreak = isOpeningBreakShot;
    g_undoBackup.aiTurnPending = aiTurnPending;
    g_hasUndo = true;
}

void GameModel::RestoreStateFromUndo() {
    if (!g_hasUndo) return;
    balls = g_undoBackup.balls;
    currentGameState = g_undoBackup.gameState;
    currentPlayer = g_undoBackup.currentPlayer;
    player1Info = g_undoBackup.p1Info;
    player2Info = g_undoBackup.p2Info;
    player1StraightPoolScore = g_undoBackup.p1ScoreStraight;
    player2StraightPoolScore = g_undoBackup.p2ScoreStraight;
    ballsOnTableCount = g_undoBackup.ballsOnTable;
    lowestBallOnTable = g_undoBackup.lowestBall;
    player1ConsecutiveFouls = g_undoBackup.p1Fouls;
    player2ConsecutiveFouls = g_undoBackup.p2Fouls;
    isPushOutAvailable = g_undoBackup.pushOut;
    calledPocketP1 = g_undoBackup.calledP1;
    calledPocketP2 = g_undoBackup.calledP2;
    pocketCallMessage = g_undoBackup.pocketMsg;
    foulCommitted = g_undoBackup.foul;
    isOpeningBreakShot = g_undoBackup.openingBreak;
    aiTurnPending = g_undoBackup.aiTurnPending;
    // reset transient shot variables
    shotPower = 0.0f; cueSpinX = 0.0f; cueSpinY = 0.0f;
    isAiming = false;
    pocketedThisTurn.clear();
}

} // namespace pool
