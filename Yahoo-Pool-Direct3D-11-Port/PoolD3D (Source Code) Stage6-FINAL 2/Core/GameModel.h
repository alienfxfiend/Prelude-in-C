// =============================================================================
//  GameModel.h - ALL gameplay state that used to live in ~80 globals
//  Member names are identical to the original globals (minus the g_ prefix
//  where one existed) so the rules / AI / render code ports mechanically.
//  Platform independent: no Windows, Direct2D or audio dependencies.
// =============================================================================
#pragma once
#include "Constants.h"
#include "Types.h"
#include <string>
#include <vector>

namespace pool {

class GameModel {
public:
    // ---- table & turn state ------------------------------------------------------
    GameState currentGameState = SHOWING_DIALOG;
    std::vector<Ball> balls;
    int currentPlayer = 1;                                   // 1 or 2
    PlayerInfo player1Info{ NONE, 0, L"Anti-Deluvian\u2122" };
    PlayerInfo player2Info{ NONE, 0, L"Virtus Pro" };

    // ---- game type / scores ------------------------------------------------------
    GameType currentGameType = EIGHT_BALL_MODE;
    int targetScoreStraightPool = 25;
    int player1StraightPoolScore = 0, player2StraightPoolScore = 0;
    int ballsOnTableCount = 15;

    // ---- 9-ball -------------------------------------------------------------------
    int  lowestBallOnTable = 1;
    int  player1ConsecutiveFouls = 0, player2ConsecutiveFouls = 0;
    bool isPushOutAvailable = false;
    bool isPushOutShot = false;

    // ---- modes --------------------------------------------------------------------
    GameMode gameMode = HUMAN_VS_HUMAN;
    AIDifficulty aiDifficulty = MEDIUM;
    OpeningBreakMode openingBreakMode = CPU_BREAK;
    bool isPlayer2AI = false;
    bool aiTurnPending = false;
    bool isOpeningBreakShot = false;
    bool g_isPracticeMode = false;
    bool g_isDemoMode = false;
    bool cheatModeEnabled = false;

    // ---- shot bookkeeping ---------------------------------------------------------
    bool foulCommitted = false;
    std::wstring gameOverMessage;
    bool firstBallPocketedAfterBreak = false;
    std::vector<int> pocketedThisTurn;
    int calledPocketP1 = -1, calledPocketP2 = -1;            // pocket (0-5) called for the 8-ball
    int currentlyHoveredPocket = -1;
    std::wstring pocketCallMessage;
    int lastEightBallPocketIndex = -1;
    int called = -1;
    bool cueBallPocketed = false;
    int   firstHitBallIdThisShot = -1;
    float firstHitTimeThisShot = -1.0f;
    bool  cueHitObjectBallThisShot = false;
    bool  railHitAfterContact = false;
    std::vector<PocketEvent> g_pocketHistory;                // LIFO

    // ---- HUD counters (frames) ----------------------------------------------------
    int foulDisplayCounter = 0;
    int g_scratchDisplayCounter = 0;
    int shootAgainDisplayCounter = 0;
    int comboShotDisplayCounter = 0;
    int consecutivePocketShotStreak = 0;

    // ---- AI ------------------------------------------------------------------------
    AIPlannedShot aiPlannedShotDetails{ 0, 0, 0, 0, false };
    bool aiIsDisplayingAim = false;
    int  aiAimDisplayFramesLeft = 0;

    // ---- hints / trails ------------------------------------------------------------
    bool g_hintActive = false;
    int  g_hintTargetBallId = -1;
    int  g_hintIndex = 0;
    ShotTrails g_lastShotTrails;                             // previous shot
    ShotTrails g_tempShotTrails;                             // being recorded

    // ---- names / stats / flags that rules read or write -----------------------------
    std::wstring g_player1Name = L"Anti-Deluvian\u2122";
    std::wstring g_player2Name = L"NetBurst-Hex\u2122";
    std::wstring g_aiName      = L"Virtus Pro\u2122";
    std::wstring g_ai1Name     = L"Johnny Cache";
    PlayerStats  g_stats;
    bool g_soundEffectsMuted = false;                        // gates every sound the rules/physics request
    int  g_spinPopupLingerCounter = 0;
    gfx::Vec2 g_spinPopupCenter{ 512.0f, 350.0f };            // centre of the 1024x700 client area

    // ---- cue / aiming input state --------------------------------------------------
    bool isAiming = false;
    bool isDraggingCueBall = false;
    bool isDraggingStick = false;
    bool isSettingEnglish = false;
    gfx::Vec2 aimStartPoint{ 0, 0 };
    float cueAngle = 0.0f;
    float shotPower = 0.0f;
    float cueSpinX = 0.0f, cueSpinY = 0.0f;                  // -1 .. 1
    float pocketFlashTimer = 0.0f;
    int   draggingBallId = -1;
    bool  keyboardAimingActive = false;

    // ---- undo ----------------------------------------------------------------------
    GameStateBackup g_undoBackup;
    bool g_hasUndo = false;

    // ---- queries / helpers (originals: GetBallById, GetCueBall, ...) ----------------
    Ball*       GetBallById(int id);
    const Ball* GetBallById(int id) const;
    Ball*       GetCueBall()       { return GetBallById(0); }
    const Ball* GetCueBall() const { return GetBallById(0); }
    bool AreBallsMoving() const;
    bool IsPlayerOnEightBall(int player) const;
    void UpdateLowestBall();
    bool IsValidCueBallPosition(float x, float y, bool checkHeadstring) const;
    void RespawnCueBall(bool behindHeadstring);              // ball-in-hand placement + state change
    void SaveStateForUndo();
    void RestoreStateFromUndo();
};

} // namespace pool
