// =============================================================================
//  AIPlayer.h - the CPU opponent (shot search, evaluation, cue-ball placement, break, hints)
//
//  Generated from your V76 AI code: every function body and comment is the ORIGINAL text.
//  Only the function signatures became members of this class, D2D1_POINT_2F became gfx::Vec2, and the
//  globals the AI reads/writes are bound by reference under their original names (see POOL_AI_FIELDS).
//  Proven identical to the original by Tests/AITests.cpp.
// =============================================================================
#pragma once
#include <vector>
#include "../Core/GameEvents.h"
#include "../Core/GameModel.h"
#include "../Core/Rules.h"
#include "AIShotInfo.h"

namespace pool {

#define POOL_AI_FIELDS(X) \
    X(int, aiAimDisplayFramesLeft) \
    X(AIDifficulty, aiDifficulty) \
    X(bool, aiIsDisplayingAim) \
    X(AIPlannedShot, aiPlannedShotDetails) \
    X(bool, aiTurnPending) \
    X(std::vector<Ball>, balls) \
    X(int, ballsOnTableCount) \
    X(int, calledPocketP1) \
    X(int, calledPocketP2) \
    X(float, cueAngle) \
    X(float, cueSpinX) \
    X(float, cueSpinY) \
    X(GameState, currentGameState) \
    X(GameType, currentGameType) \
    X(int, currentPlayer) \
    X(bool, g_hintActive) \
    X(bool, g_isDemoMode) \
    X(bool, isOpeningBreakShot) \
    X(bool, isPlayer2AI) \
    X(bool, isPushOutAvailable) \
    X(bool, isPushOutShot) \
    X(int, lowestBallOnTable) \
    X(PlayerInfo, player1Info) \
    X(PlayerInfo, player2Info) \
    X(float, shotPower)

class AIPlayer : public IAIController {
public:
    AIPlayer(GameModel& model, Rules& rules);

    // ---- IAIController (called by GameController::Update) ----
    void AIMakeDecision() override;      // pick a pocket for the 8-ball or plan a shot (sets aiPlannedShotDetails)
    void AIPlaceCueBall() override;      // ball in hand placement
    void AIBreakShot() override;         // opening break

    // ---- hints (the H key): cache of all candidate shots for the human player ----
    std::vector<AIShotInfo> cachedHints; // was g_cachedHints
    void InvalidateHints() { cachedHints.clear(); }     // wire to IGameEvents::OnHintsInvalidated / physics ApplyShot

    // ---- shot search / evaluation (public so hints and tests can use them) ----
    void AIFindBankShots(Ball* targetBall, std::vector<AIShotInfo>& possibleShots);
    float EvaluateTableState(int player, Ball* cueBall);
    gfx::Vec2 GetPocketAimTarget(int p);
    gfx::Vec2 ComputeAdaptiveAimTarget(int pocketIndex, Ball* targetBall, Ball* cueBall);
    float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank);
    AIShotInfo EvaluateShot_8Ball(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath = false);
    AIShotInfo EvaluateShot_StraightPool(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath = false);
    float EvaluateTableState_StraightPool(Ball* cueBall);
    std::vector<AIShotInfo> AIFindAllShots_8Ball();
    AIShotInfo AIFindBestShot_8Ball();
    std::vector<AIShotInfo> AIFindAllShots_StraightPool();
    AIShotInfo AIFindBestShot_StraightPool();
    float EvaluateTableState_NineBall(Ball* cueBall);
    AIShotInfo EvaluateShot_NineBall(Ball* targetBall, int pocketIndex, bool isBank, bool isCombo, bool relaxedPath = false);
    std::vector<AIShotInfo> AIFindAllShots_NineBall();
    AIShotInfo AIFindBestShot_NineBall();
    gfx::Vec2 CalculateGhostBallPos(Ball* targetBall, gfx::Vec2 targetPos);
    bool IsPathClear(gfx::Vec2 start, gfx::Vec2 end, int ignoredBallId1, int ignoredBallId2, float clearanceMult = 2.02f);
    Ball* FindFirstHitBall(gfx::Vec2 start, float angle, float& hitDistSq);
    bool IsValidAIAimAngle(float angle);

private:
    // original helper names, forwarded to the model / rules
    Ball* GetBallById(int id) { return m_.GetBallById(id); }
    Ball* GetCueBall() { return m_.GetCueBall(); }
    bool IsPlayerOnEightBall(int p) const { return m_.IsPlayerOnEightBall(p); }
    bool IsValidCueBallPosition(float x, float y, bool checkHeadstring) const { return m_.IsValidCueBallPosition(x, y, checkHeadstring); }
    void RespawnCueBall(bool behindHeadstring) { m_.RespawnCueBall(behindHeadstring); }
    static float GetDistanceToNearestRail(float x, float y);

    GameModel& m_;
    Rules& m_rules;

#define POOL_AI_DECL_REF(T, N) T& N;
    POOL_AI_FIELDS(POOL_AI_DECL_REF)
#undef POOL_AI_DECL_REF
};

} // namespace pool
