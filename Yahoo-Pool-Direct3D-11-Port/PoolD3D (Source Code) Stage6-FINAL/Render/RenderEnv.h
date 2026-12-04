// =============================================================================
//  RenderEnv.h - everything the game's drawing code reads, in one place
//
//  RenderEnv owns the draw-only state (text formats, sprite bitmaps, mouse position, animation clock) and
//  points at the game state (GameModel, Table, Rules, AIPlayer).  RenderBase gives the ported drawing
//  functions the original global names as references, so their bodies read exactly like your original code.
//  Drawing never changes game state, with ONE exception kept from the original: DrawScene counts down
//  g_spinPopupLingerCounter.
// =============================================================================
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../AI/AIPlayer.h"
#include "../Core/Constants.h"
#include "../Core/Geometry2D.h"
#include "../Core/GameModel.h"
#include "../Core/Rules.h"
#include "../Core/Settings.h"
#include "../Core/Table.h"
#include "Canvas.h"

namespace render {

struct PtMouse { long x = 0, y = 0; };                       // mouse in LOGICAL coordinates (renderer.WindowToLogical)

struct RenderEnv {
    RenderEnv(pool::GameModel& m, const pool::AppSettings& a, const pool::Table& t, const pool::Rules& r, pool::AIPlayer& ai_);
    ~RenderEnv();
    RenderEnv(const RenderEnv&) = delete;
    RenderEnv& operator=(const RenderEnv&) = delete;

    // ---- game state the drawing code reads ----
    pool::GameModel& model;
    const pool::AppSettings& app;
    const pool::Table& table;
    const pool::Rules& rules;
    pool::AIPlayer& ai;

    // ---- per-frame inputs (call BeginFrame before drawing) ----
    void BeginFrame(gfx::Vec2 mouseLogical, unsigned long long clockMs);   // also sets ptMouse (tests / tools)
    void BeginFrame(unsigned long long clockMs);                            // game: ptMouse is maintained by the mouse handlers
    gfx::Color TABLE_COLOR;                                   // felt colour from AppSettings
    bool g_debugMode = true, g_tracePaths = true, g_nineBallTracking = true;
    int  g_p1SpriteIndex = 0, g_p2SpriteIndex = 13;
    PtMouse ptMouse;
    unsigned long long nowMs = 0;                             // was GetTickCount64()
    // The felt-grain layer draws 20,000 random specks every frame. It used the global rand(), which also fed gameplay
    // randomness; the renderer now has its own generator (re-seeded from the frame clock, so the grain still changes every frame).
    unsigned int rngState = 1;
    int NextRand() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return int((rngState >> 8) & 0x7FFF); }

    // ---- resources ----
    void InitTextResources();                                 // the four DirectWrite formats of CreateDeviceResources
    void SetSpriteTexture(int index, std::shared_ptr<gfx::Texture> t);   // 0..23, your PNG character sprites
    gx::Factory factory;
    gx::TextFactory textFactory;
    gx::Factory* pFactory = &factory;
    gx::TextFactory* pDWriteFactory = &textFactory;
    gx::TextFormatObj* pTextFormat = nullptr;                 // Segoe UI 16
    gx::TextFormatObj* pTextFormatBold = nullptr;             // Segoe UI 16 bold
    gx::TextFormatObj* pLargeTextFormat = nullptr;            // Impact 48 bold
    gx::TextFormatObj* pBallNumFormat = nullptr;              // Segoe UI 10 bold
    gx::Bitmap* g_pSpriteBitmaps[24] = {};
};

// Gives the drawing code the original names.
class RenderBase {
public:
    explicit RenderBase(RenderEnv& e)
        : env_(e),
      aiIsDisplayingAim(e.model.aiIsDisplayingAim),
      aiPlannedShotDetails(e.model.aiPlannedShotDetails),
      balls(e.model.balls),
      calledPocketP1(e.model.calledPocketP1),
      calledPocketP2(e.model.calledPocketP2),
      cheatModeEnabled(e.model.cheatModeEnabled),
      comboShotDisplayCounter(e.model.comboShotDisplayCounter),
      cueAngle(e.model.cueAngle),
      cueSpinX(e.model.cueSpinX),
      cueSpinY(e.model.cueSpinY),
      currentGameState(e.model.currentGameState),
      currentGameType(e.model.currentGameType),
      currentPlayer(e.model.currentPlayer),
      currentlyHoveredPocket(e.model.currentlyHoveredPocket),
      foulDisplayCounter(e.model.foulDisplayCounter),
      g_hintActive(e.model.g_hintActive),
      g_hintTargetBallId(e.model.g_hintTargetBallId),
      g_isDemoMode(e.model.g_isDemoMode),
      g_isPracticeMode(e.model.g_isPracticeMode),
      g_lastShotTrails(e.model.g_lastShotTrails),
      g_scratchDisplayCounter(e.model.g_scratchDisplayCounter),
      g_spinPopupLingerCounter(e.model.g_spinPopupLingerCounter),
      g_tempShotTrails(e.model.g_tempShotTrails),
      gameOverMessage(e.model.gameOverMessage),
      isAiming(e.model.isAiming),
      isDraggingCueBall(e.model.isDraggingCueBall),
      isDraggingStick(e.model.isDraggingStick),
      isOpeningBreakShot(e.model.isOpeningBreakShot),
      isPlayer2AI(e.model.isPlayer2AI),
      isPushOutAvailable(e.model.isPushOutAvailable),
      isSettingEnglish(e.model.isSettingEnglish),
      lowestBallOnTable(e.model.lowestBallOnTable),
      player1ConsecutiveFouls(e.model.player1ConsecutiveFouls),
      player1Info(e.model.player1Info),
      player1StraightPoolScore(e.model.player1StraightPoolScore),
      player2ConsecutiveFouls(e.model.player2ConsecutiveFouls),
      player2Info(e.model.player2Info),
      player2StraightPoolScore(e.model.player2StraightPoolScore),
      pocketFlashTimer(e.model.pocketFlashTimer),
      shootAgainDisplayCounter(e.model.shootAgainDisplayCounter),
      shotPower(e.model.shotPower),
      targetScoreStraightPool(e.model.targetScoreStraightPool),
      TABLE_COLOR(e.TABLE_COLOR),
      g_debugMode(e.g_debugMode),
      g_nineBallTracking(e.g_nineBallTracking),
      g_p1SpriteIndex(e.g_p1SpriteIndex),
      g_p2SpriteIndex(e.g_p2SpriteIndex),
      g_tracePaths(e.g_tracePaths),
      nowMs(e.nowMs),
      pBallNumFormat(e.pBallNumFormat),
      pDWriteFactory(e.pDWriteFactory),
      pFactory(e.pFactory),
      pLargeTextFormat(e.pLargeTextFormat),
      pTextFormat(e.pTextFormat),
      pTextFormatBold(e.pTextFormatBold),
      ptMouse(e.ptMouse),
      g_pSpriteBitmaps(e.g_pSpriteBitmaps)
    {}
protected:
    RenderEnv& env_;
    bool& aiIsDisplayingAim;
    pool::AIPlannedShot& aiPlannedShotDetails;
    std::vector<pool::Ball>& balls;
    int& calledPocketP1;
    int& calledPocketP2;
    bool& cheatModeEnabled;
    int& comboShotDisplayCounter;
    float& cueAngle;
    float& cueSpinX;
    float& cueSpinY;
    pool::GameState& currentGameState;
    pool::GameType& currentGameType;
    int& currentPlayer;
    int& currentlyHoveredPocket;
    int& foulDisplayCounter;
    bool& g_hintActive;
    int& g_hintTargetBallId;
    bool& g_isDemoMode;
    bool& g_isPracticeMode;
    pool::ShotTrails& g_lastShotTrails;
    int& g_scratchDisplayCounter;
    int& g_spinPopupLingerCounter;
    pool::ShotTrails& g_tempShotTrails;
    std::wstring& gameOverMessage;
    bool& isAiming;
    bool& isDraggingCueBall;
    bool& isDraggingStick;
    bool& isOpeningBreakShot;
    bool& isPlayer2AI;
    bool& isPushOutAvailable;
    bool& isSettingEnglish;
    int& lowestBallOnTable;
    int& player1ConsecutiveFouls;
    pool::PlayerInfo& player1Info;
    int& player1StraightPoolScore;
    int& player2ConsecutiveFouls;
    pool::PlayerInfo& player2Info;
    int& player2StraightPoolScore;
    float& pocketFlashTimer;
    int& shootAgainDisplayCounter;
    float& shotPower;
    int& targetScoreStraightPool;
    gfx::Color& TABLE_COLOR;
    bool& g_debugMode;
    bool& g_nineBallTracking;
    int& g_p1SpriteIndex;
    int& g_p2SpriteIndex;
    bool& g_tracePaths;
    unsigned long long& nowMs;
    gx::TextFormatObj*& pBallNumFormat;
    gx::TextFactory*& pDWriteFactory;
    gx::Factory*& pFactory;
    gx::TextFormatObj*& pLargeTextFormat;
    gx::TextFormatObj*& pTextFormat;
    gx::TextFormatObj*& pTextFormatBold;
    PtMouse& ptMouse;
    gx::Bitmap* (&g_pSpriteBitmaps)[24];

    // helpers under their original names
    int rand() { return env_.NextRand(); }                   // shadows ::rand() inside the renderers (see RenderEnv::rngState)
    pool::Ball* GetBallById(int id) { return env_.model.GetBallById(id); }
    pool::Ball* GetCueBall() { return env_.model.GetCueBall(); }
    bool IsPlayerOnEightBall(int p) const { return env_.model.IsPlayerOnEightBall(p); }
    bool AreBallsMoving() const { return env_.model.AreBallsMoving(); }
    bool IsValidCueBallPosition(float x, float y, bool checkHeadstring) const { return env_.model.IsValidCueBallPosition(x, y, checkHeadstring); }
    bool IsBallTouchingPocketMask_(const pool::Ball& b, int p) const { return env_.table.IsBallTouchingPocketMask(b, p); }
    bool IsWrongTargetForCurrentPlayer(const pool::Ball* b) const { return env_.rules.IsWrongTargetForCurrentPlayer(b); }
    pool::Ball* FindFirstHitBall(gfx::Vec2 start, float angle, float& hitDistSq) { return env_.ai.FindFirstHitBall(start, angle, hitDistSq); }
    bool FindFirstRailIntersection(gfx::Vec2 s, gfx::Vec2 e, gfx::Vec2& out) const { return env_.table.FindFirstRailIntersection(s, e, out); }
};

} // namespace render
