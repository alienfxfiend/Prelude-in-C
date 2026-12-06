// =============================================================================
//  Rules.h - turn flow, fouls, ball assignment, game over, racks
//  Ported from ProcessShotResults / SwitchTurns / AssignPlayerBallTypes /
//  RecountEightBallGroupProgressFromTable / CheckGameOverConditions / FinalizeGame /
//  CheckAndTransitionToPocketChoice / RespawnBall / HandleCheatDropPocket /
//  ReRackStraightPool / ReRackPracticeMode / InitGame.
//
//  The class holds a reference to every GameModel field under its ORIGINAL global
//  name, so the ported function bodies read exactly like your original code.
// =============================================================================
#pragma once
#include <random>
#include <string>
#include "GameEvents.h"
#include "GameModel.h"

namespace pool {

// (type, name) of every model field the rules touch
#define POOL_RULES_FIELDS(X) \
    X(std::vector<Ball>, balls) X(GameState, currentGameState) X(int, currentPlayer) \
    X(PlayerInfo, player1Info) X(PlayerInfo, player2Info) X(GameType, currentGameType) \
    X(int, targetScoreStraightPool) X(int, player1StraightPoolScore) X(int, player2StraightPoolScore) \
    X(int, ballsOnTableCount) X(int, lowestBallOnTable) X(int, player1ConsecutiveFouls) X(int, player2ConsecutiveFouls) \
    X(bool, isPushOutAvailable) X(bool, isPushOutShot) X(GameMode, gameMode) X(AIDifficulty, aiDifficulty) \
    X(OpeningBreakMode, openingBreakMode) X(bool, isPlayer2AI) X(bool, aiTurnPending) X(bool, isOpeningBreakShot) \
    X(bool, g_isPracticeMode) X(bool, g_isDemoMode) X(bool, foulCommitted) X(std::wstring, gameOverMessage) \
    X(std::vector<int>, pocketedThisTurn) X(int, calledPocketP1) X(int, calledPocketP2) X(int, currentlyHoveredPocket) \
    X(std::wstring, pocketCallMessage) X(int, lastEightBallPocketIndex) X(int, firstHitBallIdThisShot) \
    X(float, firstHitTimeThisShot) X(bool, cueHitObjectBallThisShot) X(bool, railHitAfterContact) \
    X(std::vector<PocketEvent>, g_pocketHistory) X(int, foulDisplayCounter) X(int, g_scratchDisplayCounter) \
    X(int, shootAgainDisplayCounter) X(int, comboShotDisplayCounter) X(int, consecutivePocketShotStreak) \
    X(AIPlannedShot, aiPlannedShotDetails) X(bool, aiIsDisplayingAim) X(int, aiAimDisplayFramesLeft) \
    X(ShotTrails, g_lastShotTrails) X(ShotTrails, g_tempShotTrails) X(bool, isAiming) X(bool, isDraggingCueBall) \
    X(bool, isSettingEnglish) X(float, cueAngle) X(float, shotPower) X(float, cueSpinX) X(float, cueSpinY) \
    X(bool, g_hasUndo) X(std::wstring, g_player1Name) X(PlayerStats, g_stats) X(bool, g_soundEffectsMuted) \
    X(int, g_spinPopupLingerCounter)

class Rules {
public:
    explicit Rules(GameModel& model);
    void SetEvents(IGameEvents* e) { m_ev = e; }
    void SeedRng(unsigned s) { m_rng.seed(s); }               // practice / 9-ball rack shuffles

    void InitGame(bool reseedRand = true);                    // new game: rack, who breaks, reset counters
    void ProcessShotResults();                                // called when all balls stop
    void SwitchTurns();
    bool AssignPlayerBallTypes(BallType firstPocketedType, bool creditShooter = true);
    void RecountEightBallGroupProgressFromTable();
    void CheckGameOverConditions(bool eightBallPocketed, bool cueBallPocketed);
    void FinalizeGame(int winner, int loser, const std::wstring& reason);
    void CheckAndTransitionToPocketChoice(int playerID);
    void RespawnBall(int ballId);                             // re-spot a ball (9-ball foul on the 9)
    void HandleCheatDropPocket(Ball* b, int p);
    void ReRackStraightPool();
    void ReRackPracticeMode();
    bool IsWrongTargetForCurrentPlayer(const Ball* ball) const;

private:
    // model helpers under their original names
    Ball* GetBallById(int id) { return m_.GetBallById(id); }
    Ball* GetCueBall() { return m_.GetCueBall(); }
    bool IsPlayerOnEightBall(int p) const { return m_.IsPlayerOnEightBall(p); }
    void UpdateLowestBall() { m_.UpdateLowestBall(); }
    void RespawnCueBall(bool behindHeadstring) { m_.RespawnCueBall(behindHeadstring); }
    void Sound(GameSound s) { if (!g_soundEffectsMuted && m_ev) m_ev->PlaySound(s); }

    GameModel& m_;
    IGameEvents* m_ev = nullptr;
    std::mt19937 m_rng{ std::random_device{}() };

    // references to the model's fields (original names)
#define POOL_DECL_REF(T, N) T& N;
    POOL_RULES_FIELDS(POOL_DECL_REF)
#undef POOL_DECL_REF
};

} // namespace pool
