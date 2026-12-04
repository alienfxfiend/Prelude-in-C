#include "AppGlobals.h"
#include "../Net/UdpTransport.h"

namespace app {

// the one application object
GameApp& TheApp() { static GameApp theApp; return theApp; }

int& aiAimDisplayFramesLeft = TheApp().game.model.aiAimDisplayFramesLeft;
pool::AIDifficulty& aiDifficulty = TheApp().game.model.aiDifficulty;
bool& aiIsDisplayingAim = TheApp().game.model.aiIsDisplayingAim;
pool::AIPlannedShot& aiPlannedShotDetails = TheApp().game.model.aiPlannedShotDetails;
bool& aiTurnPending = TheApp().game.model.aiTurnPending;
gfx::Vec2& aimStartPoint = TheApp().game.model.aimStartPoint;
std::vector<pool::Ball>& balls = TheApp().game.model.balls;
int& ballsOnTableCount = TheApp().game.model.ballsOnTableCount;
int& called = TheApp().game.model.called;
int& calledPocketP1 = TheApp().game.model.calledPocketP1;
int& calledPocketP2 = TheApp().game.model.calledPocketP2;
bool& cheatModeEnabled = TheApp().game.model.cheatModeEnabled;
int& comboShotDisplayCounter = TheApp().game.model.comboShotDisplayCounter;
int& consecutivePocketShotStreak = TheApp().game.model.consecutivePocketShotStreak;
float& cueAngle = TheApp().game.model.cueAngle;
bool& cueBallPocketed = TheApp().game.model.cueBallPocketed;
bool& cueHitObjectBallThisShot = TheApp().game.model.cueHitObjectBallThisShot;
float& cueSpinX = TheApp().game.model.cueSpinX;
float& cueSpinY = TheApp().game.model.cueSpinY;
pool::GameState& currentGameState = TheApp().game.model.currentGameState;
pool::GameType& currentGameType = TheApp().game.model.currentGameType;
int& currentPlayer = TheApp().game.model.currentPlayer;
int& currentlyHoveredPocket = TheApp().game.model.currentlyHoveredPocket;
int& draggingBallId = TheApp().game.model.draggingBallId;
bool& firstBallPocketedAfterBreak = TheApp().game.model.firstBallPocketedAfterBreak;
int& firstHitBallIdThisShot = TheApp().game.model.firstHitBallIdThisShot;
float& firstHitTimeThisShot = TheApp().game.model.firstHitTimeThisShot;
bool& foulCommitted = TheApp().game.model.foulCommitted;
int& foulDisplayCounter = TheApp().game.model.foulDisplayCounter;
std::wstring& g_ai1Name = TheApp().game.model.g_ai1Name;
std::wstring& g_aiName = TheApp().game.model.g_aiName;
bool& g_hasUndo = TheApp().game.model.g_hasUndo;
bool& g_hintActive = TheApp().game.model.g_hintActive;
int& g_hintIndex = TheApp().game.model.g_hintIndex;
int& g_hintTargetBallId = TheApp().game.model.g_hintTargetBallId;
bool& g_isDemoMode = TheApp().game.model.g_isDemoMode;
bool& g_isPracticeMode = TheApp().game.model.g_isPracticeMode;
pool::ShotTrails& g_lastShotTrails = TheApp().game.model.g_lastShotTrails;
std::wstring& g_player1Name = TheApp().game.model.g_player1Name;
std::wstring& g_player2Name = TheApp().game.model.g_player2Name;
std::vector<pool::PocketEvent>& g_pocketHistory = TheApp().game.model.g_pocketHistory;
int& g_scratchDisplayCounter = TheApp().game.model.g_scratchDisplayCounter;
bool& g_soundEffectsMuted = TheApp().game.model.g_soundEffectsMuted;
gfx::Vec2& g_spinPopupCenter = TheApp().game.model.g_spinPopupCenter;
int& g_spinPopupLingerCounter = TheApp().game.model.g_spinPopupLingerCounter;
pool::PlayerStats& g_stats = TheApp().game.model.g_stats;
pool::ShotTrails& g_tempShotTrails = TheApp().game.model.g_tempShotTrails;
pool::GameStateBackup& g_undoBackup = TheApp().game.model.g_undoBackup;
pool::GameMode& gameMode = TheApp().game.model.gameMode;
std::wstring& gameOverMessage = TheApp().game.model.gameOverMessage;
bool& isAiming = TheApp().game.model.isAiming;
bool& isDraggingCueBall = TheApp().game.model.isDraggingCueBall;
bool& isDraggingStick = TheApp().game.model.isDraggingStick;
bool& isOpeningBreakShot = TheApp().game.model.isOpeningBreakShot;
bool& isPlayer2AI = TheApp().game.model.isPlayer2AI;
bool& isPushOutAvailable = TheApp().game.model.isPushOutAvailable;
bool& isPushOutShot = TheApp().game.model.isPushOutShot;
bool& isSettingEnglish = TheApp().game.model.isSettingEnglish;
bool& keyboardAimingActive = TheApp().game.model.keyboardAimingActive;
int& lastEightBallPocketIndex = TheApp().game.model.lastEightBallPocketIndex;
int& lowestBallOnTable = TheApp().game.model.lowestBallOnTable;
pool::OpeningBreakMode& openingBreakMode = TheApp().game.model.openingBreakMode;
int& player1ConsecutiveFouls = TheApp().game.model.player1ConsecutiveFouls;
pool::PlayerInfo& player1Info = TheApp().game.model.player1Info;
int& player1StraightPoolScore = TheApp().game.model.player1StraightPoolScore;
int& player2ConsecutiveFouls = TheApp().game.model.player2ConsecutiveFouls;
pool::PlayerInfo& player2Info = TheApp().game.model.player2Info;
int& player2StraightPoolScore = TheApp().game.model.player2StraightPoolScore;
std::wstring& pocketCallMessage = TheApp().game.model.pocketCallMessage;
float& pocketFlashTimer = TheApp().game.model.pocketFlashTimer;
std::vector<int>& pocketedThisTurn = TheApp().game.model.pocketedThisTurn;
bool& railHitAfterContact = TheApp().game.model.railHitAfterContact;
int& shootAgainDisplayCounter = TheApp().game.model.shootAgainDisplayCounter;
float& shotPower = TheApp().game.model.shotPower;
int& targetScoreStraightPool = TheApp().game.model.targetScoreStraightPool;
gfx::Color& TABLE_COLOR = TheApp().env.TABLE_COLOR;
gfx::Color& g_customTableColor = TheApp().settings.customTableColor;
bool& g_debugMode = TheApp().settings.debugMode;
bool& g_nineBallTracking = TheApp().settings.nineBallTracking;
int& g_p1SpriteIndex = TheApp().settings.p1SpriteIndex;
int& g_p2SpriteIndex = TheApp().settings.p2SpriteIndex;
bool& g_tracePaths = TheApp().settings.tracePaths;
render::PtMouse& ptMouse = TheApp().env.ptMouse;
pool::TableColor& selectedTableColor = TheApp().settings.selectedTableColor;

std::vector<pool::AIShotInfo>& g_cachedHints = TheApp().ai.cachedHints;
std::atomic<bool> g_debugActionLock(false);
Gdiplus::Bitmap* g_pDialogPreviewBitmaps[24] = { nullptr };
Gdiplus::Bitmap* g_pSplashBitmap = nullptr;
HGLOBAL g_hSplashBuffer = nullptr;
int g_splashElapsedMs = 0;

HWND& hwndMain = TheApp().hwnd;
HINSTANCE& hInstance = TheApp().hInstance;
std::wstring& g_netPassword = TheApp().netPassword;
int& g_netPort = TheApp().netPort;

bool MusicFlag::load() const { return TheApp().audio.MusicPlaying(); }
MusicFlag& MusicFlag::operator=(bool) { return *this; }      // the audio engine owns the real flag
MusicFlag isMusicPlaying;

bool NetStartHost(int port, const std::wstring& password) {
    auto t = net::UdpTransport::CreateHost(static_cast<uint16_t>(port));
    if (!t) return false;
    return TheApp().net.StartHost(std::move(t), password);
}
bool NetStartClient(const std::string& ip, int port, const std::wstring& password) {
    uint32_t addr = 0;
    if (!net::UdpTransport::ParseIPv4(ip, addr)) return false;
    auto t = net::UdpTransport::CreateClient();
    if (!t) return false;
    net::Endpoint host; host.ip = addr; host.port = static_cast<uint16_t>(port);
    return TheApp().net.StartClient(std::move(t), host, password);
}
void NetDisconnect() { TheApp().net.Disconnect(); }
void RenderFrame() { TheApp().RenderFrame(); }
int MouseX(LPARAM l) { return TheApp().MouseX(l); }
int MouseY(LPARAM l) { return TheApp().MouseY(l); }
bool PreHandle(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT& r) { return TheApp().PreHandle(h, m, w, l, r); }

} // namespace app
