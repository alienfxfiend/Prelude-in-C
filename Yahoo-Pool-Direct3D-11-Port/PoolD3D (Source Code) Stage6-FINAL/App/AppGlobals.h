// =============================================================================
//  AppGlobals.h - the names your original window/dialog/splash code expects, bound to the new objects.
//
//  The ported WndProc, dialog procedures, splash and menu code are your ORIGINAL text.  They refer to the
//  game state by its old global names (balls, currentGameState, g_stats, ...); here those names are
//  references to the GameModel / AppSettings members, and the old helper functions (ApplyShot, InitGame,
//  PlayGameSound, NetStartHost, ...) are thin wrappers over the new classes.
// =============================================================================
#pragma once
#include "GameApp.h"
#include "../Core/Constants.h"
#include "../Core/Geometry2D.h"
#include "../Render/Canvas.h"
#include "resource.h"

namespace app {

// ---- game state under its original names ----
extern int& aiAimDisplayFramesLeft;
extern pool::AIDifficulty& aiDifficulty;
extern bool& aiIsDisplayingAim;
extern pool::AIPlannedShot& aiPlannedShotDetails;
extern bool& aiTurnPending;
extern gfx::Vec2& aimStartPoint;
extern std::vector<pool::Ball>& balls;
extern int& ballsOnTableCount;
extern int& called;
extern int& calledPocketP1;
extern int& calledPocketP2;
extern bool& cheatModeEnabled;
extern int& comboShotDisplayCounter;
extern int& consecutivePocketShotStreak;
extern float& cueAngle;
extern bool& cueBallPocketed;
extern bool& cueHitObjectBallThisShot;
extern float& cueSpinX;
extern float& cueSpinY;
extern pool::GameState& currentGameState;
extern pool::GameType& currentGameType;
extern int& currentPlayer;
extern int& currentlyHoveredPocket;
extern int& draggingBallId;
extern bool& firstBallPocketedAfterBreak;
extern int& firstHitBallIdThisShot;
extern float& firstHitTimeThisShot;
extern bool& foulCommitted;
extern int& foulDisplayCounter;
extern std::wstring& g_ai1Name;
extern std::wstring& g_aiName;
extern bool& g_hasUndo;
extern bool& g_hintActive;
extern int& g_hintIndex;
extern int& g_hintTargetBallId;
extern bool& g_isDemoMode;
extern bool& g_isPracticeMode;
extern pool::ShotTrails& g_lastShotTrails;
extern std::wstring& g_player1Name;
extern std::wstring& g_player2Name;
extern std::vector<pool::PocketEvent>& g_pocketHistory;
extern int& g_scratchDisplayCounter;
extern bool& g_soundEffectsMuted;
extern gfx::Vec2& g_spinPopupCenter;
extern int& g_spinPopupLingerCounter;
extern pool::PlayerStats& g_stats;
extern pool::ShotTrails& g_tempShotTrails;
extern pool::GameStateBackup& g_undoBackup;
extern pool::GameMode& gameMode;
extern std::wstring& gameOverMessage;
extern bool& isAiming;
extern bool& isDraggingCueBall;
extern bool& isDraggingStick;
extern bool& isOpeningBreakShot;
extern bool& isPlayer2AI;
extern bool& isPushOutAvailable;
extern bool& isPushOutShot;
extern bool& isSettingEnglish;
extern bool& keyboardAimingActive;
extern int& lastEightBallPocketIndex;
extern int& lowestBallOnTable;
extern pool::OpeningBreakMode& openingBreakMode;
extern int& player1ConsecutiveFouls;
extern pool::PlayerInfo& player1Info;
extern int& player1StraightPoolScore;
extern int& player2ConsecutiveFouls;
extern pool::PlayerInfo& player2Info;
extern int& player2StraightPoolScore;
extern std::wstring& pocketCallMessage;
extern float& pocketFlashTimer;
extern std::vector<int>& pocketedThisTurn;
extern bool& railHitAfterContact;
extern int& shootAgainDisplayCounter;
extern float& shotPower;
extern int& targetScoreStraightPool;
extern gfx::Color& TABLE_COLOR;
extern gfx::Color& g_customTableColor;
extern bool& g_debugMode;
extern bool& g_nineBallTracking;
extern int& g_p1SpriteIndex;
extern int& g_p2SpriteIndex;
extern bool& g_tracePaths;
extern render::PtMouse& ptMouse;
extern pool::TableColor& selectedTableColor;

// ---- application state ----
extern HWND& hwndMain;
extern HINSTANCE& hInstance;
extern std::vector<pool::AIShotInfo>& g_cachedHints;
extern std::atomic<bool> g_debugActionLock;
extern Gdiplus::Bitmap* g_pDialogPreviewBitmaps[24];
extern Gdiplus::Bitmap* g_pSplashBitmap;
extern HGLOBAL g_hSplashBuffer;
extern int g_splashElapsedMs;
inline const int SPLASH_TOTAL_DURATION_MS = 7000;
inline const int SPLASH_PROGRESS_INTERVAL_MS = 50;
inline const UINT_PTR SPLASH_CLOSE_TIMER_ID = 1;
inline const UINT_PTR SPLASH_PROGRESS_TIMER_ID = 2;
extern std::wstring& g_netPassword;
extern int& g_netPort;
struct MusicFlag { bool load() const; MusicFlag& operator=(bool); operator bool() const { return load(); } };
extern MusicFlag isMusicPlaying;

// ---- helper functions under their original names ----
inline pool::Ball* GetBallById(int id) { return TheApp().game.model.GetBallById(id); }
inline pool::Ball* GetCueBall() { return TheApp().game.model.GetCueBall(); }
inline bool IsPlayerOnEightBall(int p) { return TheApp().game.model.IsPlayerOnEightBall(p); }
inline bool AreBallsMoving() { return TheApp().game.model.AreBallsMoving(); }
inline bool IsValidCueBallPosition(float x, float y, bool h) { return TheApp().game.model.IsValidCueBallPosition(x, y, h); }
inline void RespawnCueBall(bool h) { TheApp().game.model.RespawnCueBall(h); }
inline void UpdateLowestBall() { TheApp().game.model.UpdateLowestBall(); }
inline void SaveStateForUndo() { TheApp().game.model.SaveStateForUndo(); }
inline void RestoreStateFromUndo() { TheApp().game.model.RestoreStateFromUndo(); }
inline bool IsBallTouchingPocketMask_D2D(const pool::Ball& b, int p) { return TheApp().game.table.IsBallTouchingPocketMask(b, p); }
inline void InitGame() { TheApp().game.rules.InitGame(); }
inline void SwitchTurns() { TheApp().game.rules.SwitchTurns(); }
inline void ApplyShot(float power, float angle, float sx, float sy) { TheApp().game.physics.ApplyShot(power, angle, sx, sy); }
inline void GameUpdate() { TheApp().game.Update(); }
inline void SkipCurrentShot() { TheApp().game.SkipCurrentShot(); }
inline void HandleCheatDropPocket(pool::Ball* b, int p) { TheApp().game.rules.HandleCheatDropPocket(b, p); }
inline void CheckAndTransitionToPocketChoice(int p) { TheApp().game.rules.CheckAndTransitionToPocketChoice(p); }
inline void FinalizeGame(int w, int l, const std::wstring& r) { TheApp().game.rules.FinalizeGame(w, l, r); }
inline bool IsWrongTargetForCurrentPlayer(const pool::Ball* b) { return TheApp().game.rules.IsWrongTargetForCurrentPlayer(b); }
inline bool IsLocalPlayerTurn() { return TheApp().net.IsLocalPlayerTurn(); }
inline void PlayGameSound(int id) { if (!TheApp().game.model.g_soundEffectsMuted) TheApp().audio.PlayResource(id); }
inline void StartMidi(HWND h, int) { TheApp().audio.StartMusic(h); }
inline void StopMidi() { TheApp().audio.StopMusic(); }
inline void SaveSettings() { TheApp().SaveSettings(); }
inline void LoadSettings() { TheApp().LoadSettings(); }
void UpdateWindowTitle();
// ---- network (the ported dialog calls these exactly as before) ----
bool NetStartHost(int port, const std::wstring& password);
bool NetStartClient(const std::string& ip, int port, const std::wstring& password);
void NetDisconnect();
inline std::vector<pool::AIShotInfo> AIFindAllShots_8Ball() { return TheApp().ai.AIFindAllShots_8Ball(); }
inline std::vector<pool::AIShotInfo> AIFindAllShots_NineBall() { return TheApp().ai.AIFindAllShots_NineBall(); }
inline std::vector<pool::AIShotInfo> AIFindAllShots_StraightPool() { return TheApp().ai.AIFindAllShots_StraightPool(); }
inline pool::AIShotInfo AIFindBestShot_8Ball() { return TheApp().ai.AIFindBestShot_8Ball(); }
inline pool::AIShotInfo AIFindBestShot_NineBall() { return TheApp().ai.AIFindBestShot_NineBall(); }
inline pool::AIShotInfo AIFindBestShot_StraightPool() { return TheApp().ai.AIFindBestShot_StraightPool(); }
inline void NetSendCueBallPos(float x, float y) { TheApp().net.SendCueBallPos(x, y); }
inline void NetSendPocketCall(int p) { TheApp().net.SendPocketCall(p); }
inline bool NetConnected() { return TheApp().net.IsConnected(); }
inline bool NetAuthDone() { return TheApp().net.IsAuthenticated(); }
inline net::NetworkRole NetRole() { return TheApp().net.Role(); }
inline const std::wstring& NetStatus() { return TheApp().net.Status(); }

// ---- functions defined in the ported files: see AppPorted.h (generated) ----
void RenderFrame();
int MouseX(LPARAM);
int MouseY(LPARAM);
bool PreHandle(HWND, UINT, WPARAM, LPARAM, LRESULT&);

} // namespace app

#include "AppPorted.h"
