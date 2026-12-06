// Shared helpers for the differential tests: compare two complete GameModel states.
#pragma once
#include "Core/GameModel.h"

namespace testsupport {
using namespace pool;

inline bool SameBalls(const std::vector<Ball>& a, const std::vector<Ball>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].id != b[i].id || a[i].type != b[i].type || a[i].x != b[i].x || a[i].y != b[i].y || a[i].vx != b[i].vx ||
            a[i].vy != b[i].vy || a[i].isPocketed != b[i].isPocketed) return false;
    return true;
}
inline const char* DiffState(const GameModel& a, const GameModel& b) {
#define F(n) if (!(a.n == b.n)) return #n;
    if (!SameBalls(a.balls, b.balls)) return "balls";
    F(currentGameState) F(currentPlayer) F(player1Info.assignedType) F(player1Info.ballsPocketedCount)
    F(player2Info.assignedType) F(player2Info.ballsPocketedCount) F(currentGameType) F(ballsOnTableCount) F(lowestBallOnTable)
    F(isPushOutAvailable) F(isPushOutShot) F(aiTurnPending) F(isOpeningBreakShot) F(foulCommitted) F(gameOverMessage)
    F(pocketedThisTurn) F(calledPocketP1) F(calledPocketP2) F(currentlyHoveredPocket) F(pocketCallMessage)
    F(cueAngle) F(shotPower) F(cueSpinX) F(cueSpinY) F(g_hintActive) F(g_hintIndex)
    F(aiIsDisplayingAim) F(aiAimDisplayFramesLeft) F(aiPlannedShotDetails.isValid) F(aiPlannedShotDetails.angle)
    F(aiPlannedShotDetails.power) F(aiPlannedShotDetails.spinX) F(aiPlannedShotDetails.spinY)
#undef F
    return nullptr;
}
} // namespace testsupport
