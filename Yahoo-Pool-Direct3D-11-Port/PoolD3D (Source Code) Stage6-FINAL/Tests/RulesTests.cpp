// =============================================================================
//  RulesTests.cpp - Stage 3 tests for Core/Rules + Core/GameController
//    g++ -std=c++20 -I. Tests/RulesTests.cpp Core/*.cpp -o rules_tests && ./rules_tests
//  1) Differential: your ORIGINAL rule functions (verbatim) vs pool::Rules on tens of thousands of
//     random game states; the complete model state AND the sound/stat/network event log must match.
//  2) Explicit rule outcomes (8-ball, 9-ball, straight pool, practice, racks, break selection).
//  3) GameController: AI scheduling and randomized full-game playouts with invariant checks.
// =============================================================================
#include "Core/GameController.h"
#include "Core/Geometry2D.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace pool;

static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)

// ------------------------------------------------------------------ event recorder ---------------
static const char* SoundName(GameSound s) {
    switch (s) { case GameSound::Cue: return "Cue"; case GameSound::Pocket: return "Pocket"; case GameSound::Wall: return "Wall";
                 case GameSound::Hit: return "Hit"; case GameSound::Rack: return "Rack"; case GameSound::Won: return "Won";
                 case GameSound::Loss: return "Loss"; case GameSound::Foul: return "Foul"; }
    return "?";
}
struct EvLog : IGameEvents {
    std::vector<std::string> log; bool host = false;
    void PlaySound(GameSound s) override { log.push_back(std::string("snd:") + SoundName(s)); }
    void OnStatsChanged() override { log.push_back("save"); }
    void OnShotResolved() override { log.push_back("netsync"); }
    bool IsNetworkHost() override { return host; }
};

// =============================================================================
//  The ORIGINAL rules code, with the original global names mapped onto a GameModel
// =============================================================================
namespace orig {
using namespace pool;
using D2D1_POINT_2F = gfx::Vec2;
namespace D2D1 { inline gfx::Vec2 Point2F(float x, float y) { return gfx::Vec2(x, y); } }

GameModel* M = nullptr;
std::vector<std::string> log;
bool g_netConnected = true, g_netAuthDone = true;
enum { IDR_WAV_CUE = 120, IDR_WAV_POCKET = 121, IDR_WAV_WALL = 122, IDR_WAV_HIT = 123, IDR_WAV_RACK = 124,
       IDR_WAV_WON = 125, IDR_WAV_LOSS = 126, IDR_WAV_FOUL = 127 };
void PlayGameSound(int id) {
    switch (id) { case IDR_WAV_POCKET: log.push_back("snd:Pocket"); break; case IDR_WAV_RACK: log.push_back("snd:Rack"); break;
                  case IDR_WAV_WON: log.push_back("snd:Won"); break; case IDR_WAV_LOSS: log.push_back("snd:Loss"); break;
                  case IDR_WAV_FOUL: log.push_back("snd:Foul"); break; default: log.push_back("snd:?"); }
}
void SaveSettings() { log.push_back("save"); }
void NetSendStateSync() { log.push_back("netsync"); }
void ReRackPracticeMode() { log.push_back("rerackPractice"); }         // not exercised (random shuffle); tested separately
Ball* GetBallById(int id) { return M->GetBallById(id); }
Ball* GetCueBall() { return M->GetCueBall(); }
bool IsPlayerOnEightBall(int p) { return M->IsPlayerOnEightBall(p); }
void UpdateLowestBall() { M->UpdateLowestBall(); }
void RespawnCueBall(bool b) { M->RespawnCueBall(b); }
bool AreBallsMoving() { return M->AreBallsMoving(); }

// forward declarations (the original had these as prototypes near the top of the file)
void ProcessShotResults(); bool AssignPlayerBallTypes(BallType firstPocketedType, bool creditShooter = true);
void RecountEightBallGroupProgressFromTable(); void FinalizeGame(int winner, int loser, const std::wstring& reason);
void CheckGameOverConditions(bool eightBallPocketed, bool cueBallPocketed); void SwitchTurns();
void CheckAndTransitionToPocketChoice(int playerID); void RespawnBall(int ballId);
void HandleCheatDropPocket(Ball* b, int p); void ReRackStraightPool(); bool IsWrongTargetForCurrentPlayer(const Ball* ball);

#include "Tests/OrigRulesMacros.inc"
#include "Tests/OriginalRulesReference.inc"
#include "Tests/OrigRulesMacrosUndef.inc"
} // namespace orig

// =============================================================================
//  state comparison
// =============================================================================
static bool SameBalls(const std::vector<Ball>& a, const std::vector<Ball>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].id != b[i].id || a[i].type != b[i].type || a[i].x != b[i].x || a[i].y != b[i].y || a[i].vx != b[i].vx ||
            a[i].vy != b[i].vy || a[i].isPocketed != b[i].isPocketed) return false;
    return true;
}
static bool SameTrails(const ShotTrails& a, const ShotTrails& b) {
    if (a.size() != b.size()) return false;
    for (auto& kv : a) { auto it = b.find(kv.first); if (it == b.end() || it->second.size() != kv.second.size()) return false; }
    return true;
}
static const char* DiffState(const GameModel& a, const GameModel& b) {
#define F(n) if (!(a.n == b.n)) return #n;
    if (!SameBalls(a.balls, b.balls)) return "balls";
    F(currentGameState) F(currentPlayer) F(player1Info.assignedType) F(player1Info.ballsPocketedCount) F(player1Info.name)
    F(player2Info.assignedType) F(player2Info.ballsPocketedCount) F(player2Info.name) F(currentGameType)
    F(player1StraightPoolScore) F(player2StraightPoolScore) F(ballsOnTableCount) F(lowestBallOnTable)
    F(player1ConsecutiveFouls) F(player2ConsecutiveFouls) F(isPushOutAvailable) F(isPushOutShot) F(aiTurnPending)
    F(isOpeningBreakShot) F(foulCommitted) F(gameOverMessage) F(pocketedThisTurn) F(calledPocketP1) F(calledPocketP2)
    F(currentlyHoveredPocket) F(pocketCallMessage) F(lastEightBallPocketIndex) F(firstHitBallIdThisShot)
    F(cueHitObjectBallThisShot) F(railHitAfterContact) F(foulDisplayCounter) F(g_scratchDisplayCounter)
    F(shootAgainDisplayCounter) F(comboShotDisplayCounter) F(consecutivePocketShotStreak) F(isAiming) F(shotPower)
    F(g_stats.p1_wins) F(g_stats.p1_losses) F(g_stats.ai_wins) F(g_stats.human_vs_human_games)
    if (a.g_pocketHistory.size() != b.g_pocketHistory.size()) return "g_pocketHistory";
    if (!SameTrails(a.g_lastShotTrails, b.g_lastShotTrails)) return "g_lastShotTrails";
    if (!SameTrails(a.g_tempShotTrails, b.g_tempShotTrails)) return "g_tempShotTrails";
#undef F
    return nullptr;
}

// =============================================================================
//  random scenario generator
// =============================================================================
struct Gen {
    std::mt19937 rng;
    explicit Gen(unsigned s) : rng(s) {}
    int I(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }
    float F(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }
    bool B(int pct = 50) { return I(0, 99) < pct; }

    GameModel Model(GameType gt, bool practice) {
        GameModel m;
        m.currentGameType = gt;
        int nObj = (gt == NINE_BALL) ? 9 : 15;
        m.balls.clear();
        m.balls.push_back(Ball{ 0, CUE_BALL, F(150, 850), F(180, 490), 0, 0, GetBallColor(0), false, 0, 0 });
        for (int id = 1; id <= nObj; ++id) {
            BallType t = id == 8 ? EIGHT_BALL : id < 8 ? SOLID : STRIPE;
            m.balls.push_back(Ball{ id, t, F(150, 850), F(180, 490), 0, 0, GetBallColor(id), false, 0, 0 });
        }
        m.currentPlayer = I(1, 2);
        m.gameMode = GameMode(I(0, 2));
        m.isPlayer2AI = B();
        m.g_isDemoMode = B(10);
        m.g_isPracticeMode = practice;
        m.aiTurnPending = B(20);
        m.isOpeningBreakShot = B(25);
        m.isPushOutShot = B(15);
        m.isPushOutAvailable = B(15);
        m.g_soundEffectsMuted = B(15);
        m.targetScoreStraightPool = I(3, 40);
        m.player1StraightPoolScore = I(0, 38); m.player2StraightPoolScore = I(0, 38);
        m.player1ConsecutiveFouls = I(0, 2); m.player2ConsecutiveFouls = I(0, 2);
        m.player1Info.name = L"P1"; m.player2Info.name = L"P2";
        if (gt == EIGHT_BALL_MODE && B(70)) {
            BallType t = B() ? SOLID : STRIPE;
            m.player1Info.assignedType = t; m.player2Info.assignedType = (t == SOLID) ? STRIPE : SOLID;
        }
        m.player1Info.ballsPocketedCount = I(0, 7); m.player2Info.ballsPocketedCount = I(0, 7);
        m.calledPocketP1 = I(-1, 5); m.calledPocketP2 = I(-1, 5);
        m.lastEightBallPocketIndex = I(-1, 5);
        m.firstHitBallIdThisShot = I(-1, nObj);
        m.cueHitObjectBallThisShot = B(); m.railHitAfterContact = B();
        m.foulCommitted = false;
        m.lowestBallOnTable = I(1, 9);
        m.ballsOnTableCount = practice ? I(6, 15) : I(0, 15);
        m.currentGameState = SHOT_IN_PROGRESS;
        m.gameMode = (m.gameMode == NETWORK_PLAY && B(50)) ? HUMAN_VS_AI : m.gameMode;
        // balls pocketed this turn
        int nPocketed = practice ? I(0, 3) : I(0, 4);
        std::vector<int> ids; for (auto& b : m.balls) ids.push_back(b.id);
        std::shuffle(ids.begin(), ids.end(), rng);
        for (int k = 0; k < nPocketed; ++k) {
            m.GetBallById(ids[k])->isPocketed = true;
            m.pocketedThisTurn.push_back(ids[k]);
        }
        if (B(30)) {                                                       // earlier-turn pocketed balls
            for (int k = nPocketed; k < nPocketed + 3 && k < (int)ids.size(); ++k) if (B()) m.GetBallById(ids[k])->isPocketed = true;
        }
        if (B(40)) m.g_tempShotTrails[0] = { gfx::Vec2(1, 2), gfx::Vec2(3, 4) };
        m.g_lastShotTrails[5] = { gfx::Vec2(9, 9) };
        return m;
    }
};

// run one original-vs-new comparison. `body` runs the same operation on the (orig, new) pair.
template <class FOrig, class FNew>
static bool Compare(const GameModel& start, unsigned seed, FOrig fo, FNew fn, std::string& why) {
    GameModel A = start, B = start;
    EvLog ev; Rules rules(B); rules.SetEvents(&ev); rules.SeedRng(1);
    orig::M = &A; orig::log.clear();
    std::srand(seed); fo();
    std::srand(seed); fn(rules);
    if (const char* d = DiffState(A, B)) { why = std::string("state differs: ") + d; return false; }
    if (orig::log != ev.log) {
        why = "event log differs: orig=["; for (auto& s : orig::log) why += s + ","; why += "] new=["; for (auto& s : ev.log) why += s + ","; why += "]";
        return false;
    }
    return true;
}

static void DifferentialTests() {
    struct Row { const char* name; int cases; int mismatches; };
    long total = 0, bad = 0; std::string why; int shown = 0;
    auto run = [&](const char* name, int cases, auto&& scenario) {
        int mism = 0;
        for (int i = 0; i < cases; ++i) {
            Gen g(1000u + i * 7919u + (unsigned)name[0]);
            std::string w;
            if (!scenario(g, i, w)) { ++mism; if (shown < 6) { printf("  [%s #%d] %s\n", name, i, w.c_str()); ++shown; } }
        }
        total += cases; bad += mism;
        printf("differential %-34s %6d random states, %d mismatches\n", name, cases, mism);
    };
    static const GameType types[3] = { EIGHT_BALL_MODE, NINE_BALL, STRAIGHT_POOL };

    run("ProcessShotResults", 30000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], (i % 9) == 8);
        return Compare(m, i, [] { orig::ProcessShotResults(); }, [](Rules& r) { r.ProcessShotResults(); }, w);
    });
    run("SwitchTurns", 4000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], false); m.foulCommitted = g.B();
        return Compare(m, i, [] { orig::SwitchTurns(); }, [](Rules& r) { r.SwitchTurns(); }, w);
    });
    run("CheckGameOverConditions", 8000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], (i % 11) == 10); m.foulCommitted = g.B();
        bool e = g.B(), c = g.B();
        return Compare(m, i, [&] { orig::CheckGameOverConditions(e, c); }, [&](Rules& r) { r.CheckGameOverConditions(e, c); }, w);
    });
    run("FinalizeGame", 2000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], false); int win = g.I(1, 2);
        return Compare(m, i, [&] { orig::FinalizeGame(win, 3 - win, L"because"); }, [&](Rules& r) { r.FinalizeGame(win, 3 - win, L"because"); }, w);
    });
    // HandleCheatDropPocket takes a pointer into each model's own ball vector, so it has a dedicated loop
    {
        int mism = 0, cases = 12000;
        for (int i = 0; i < cases; ++i) {
            Gen g(555u + i * 104729u);
            GameModel start = g.Model(types[i % 3], (i % 10) == 9); start.pocketedThisTurn.clear();
            int idx = g.I(0, (int)start.balls.size() - 1), p = g.I(0, 5);
            if (start.g_isPracticeMode) start.ballsOnTableCount = g.I(3, 15);
            GameModel A = start, B = start; EvLog ev; Rules rules(B); rules.SetEvents(&ev); rules.SeedRng(1);
            orig::M = &A; orig::log.clear();
            std::srand(i); orig::HandleCheatDropPocket(&A.balls[idx], p);
            std::srand(i); rules.HandleCheatDropPocket(&B.balls[idx], p);
            const char* d = DiffState(A, B);
            if (d || orig::log != ev.log) { ++mism; if (shown < 6) { printf("  [HandleCheatDropPocket #%d] %s\n", i, d ? d : "event log"); ++shown; } }
        }
        total += cases; bad += mism;
        printf("differential %-34s %6d random states, %d mismatches\n", "HandleCheatDropPocket", cases, mism);
    }
    run("CheckAndTransitionToPocketChoice", 4000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(EIGHT_BALL_MODE, false); int pl = g.I(1, 2);
        if (g.B(60)) { m.player1Info.assignedType = m.player1Info.assignedType == NONE ? SOLID : m.player1Info.assignedType;
                       m.player2Info.assignedType = m.player1Info.assignedType == SOLID ? STRIPE : SOLID;
                       m.player1Info.ballsPocketedCount = m.player2Info.ballsPocketedCount = 7; }
        return Compare(m, i, [&] { orig::CheckAndTransitionToPocketChoice(pl); }, [&](Rules& r) { r.CheckAndTransitionToPocketChoice(pl); }, w);
    });
    run("AssignPlayerBallTypes", 2000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(EIGHT_BALL_MODE, false); BallType t = BallType(g.I(0, 4)); bool credit = g.B();
        bool ro = false, rn = false;
        bool ok = Compare(m, i, [&] { ro = orig::AssignPlayerBallTypes(t, credit); }, [&](Rules& r) { rn = r.AssignPlayerBallTypes(t, credit); }, w);
        if (ok && ro != rn) { w = "return value differs"; return false; }
        return ok;
    });
    run("RecountEightBallGroupProgress", 2000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], false);
        return Compare(m, i, [] { orig::RecountEightBallGroupProgressFromTable(); }, [](Rules& r) { r.RecountEightBallGroupProgressFromTable(); }, w);
    });
    run("RespawnBall", 2000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], false); int id = g.I(0, 9);
        return Compare(m, i, [&] { orig::RespawnBall(id); }, [&](Rules& r) { r.RespawnBall(id); }, w);
    });
    run("ReRackStraightPool", 4000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(STRAIGHT_POOL, false);
        for (auto& b : m.balls) if (b.id != 0 && g.B(80)) b.isPocketed = true;                 // leave 0-3 balls
        if (g.B()) { Ball* c = m.GetCueBall(); c->x = RACK_POS_X + g.F(-20, 80); c->y = RACK_POS_Y + g.F(-40, 40); }   // cue in the rack
        return Compare(m, i, [] { orig::ReRackStraightPool(); }, [](Rules& r) { r.ReRackStraightPool(); }, w);
    });
    run("IsWrongTargetForCurrentPlayer", 6000, [&](Gen& g, int i, std::string& w) {
        GameModel m = g.Model(types[i % 3], false);
        int id = g.I(-1, 15); const Ball* b = id < 0 ? nullptr : m.GetBallById(id);
        GameModel A = m; orig::M = &A; bool ro = orig::IsWrongTargetForCurrentPlayer(b ? A.GetBallById(id) : nullptr);
        Rules r(m); bool rn = r.IsWrongTargetForCurrentPlayer(b);
        if (ro != rn) { w = "result differs"; return false; }
        return true;
    });
    printf("differential TOTAL: %ld random states compared against your original rule code, %ld mismatches\n", total, bad);
    CHECK(bad == 0, "Rules is behaviourally identical to the original rule functions");
}

// =============================================================================
//  2) explicit rule outcomes
// =============================================================================
struct Fixture {
    GameModel m; EvLog ev; Rules r;
    explicit Fixture(GameType gt, GameMode gm = HUMAN_VS_HUMAN, bool ai = false) : r(m) {
        m.currentGameType = gt; m.gameMode = gm; m.isPlayer2AI = ai;
        r.SetEvents(&ev); r.SeedRng(42);
        m.player1Info.name = L"Alice"; m.player2Info.name = L"Bob";
        r.InitGame(false);
        m.isOpeningBreakShot = false; m.currentGameState = SHOT_IN_PROGRESS; m.currentPlayer = 1; ev.log.clear();
    }
    void Pocket(std::initializer_list<int> ids) { for (int id : ids) { m.GetBallById(id)->isPocketed = true; m.pocketedThisTurn.push_back(id); } }
    bool Logged(const char* s) const { for (auto& e : ev.log) if (e == s) return true; return false; }
};
static bool Has(const std::wstring& hay, const wchar_t* needle) { return hay.find(needle) != std::wstring::npos; }

static void EightBallTests() {
    { Fixture f(EIGHT_BALL_MODE); f.m.firstHitBallIdThisShot = 3; f.Pocket({ 3 }); f.r.ProcessShotResults();
      CHECK(f.m.player1Info.assignedType == SOLID && f.m.player2Info.assignedType == STRIPE, "8-ball: first pocketed ball on an open table assigns the groups");
      CHECK(f.m.currentPlayer == 1 && f.m.currentGameState == PLAYER1_TURN, "8-ball: shooter continues after legally pocketing");
      CHECK(f.m.player1Info.ballsPocketedCount == 1 && f.m.shootAgainDisplayCounter == HUD_TEXT_ANIMATION_FRAMES, "8-ball: count + SHOOT AGAIN animation"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.firstHitBallIdThisShot = 3; f.Pocket({ 0 }); f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 2 && f.m.currentGameState == BALL_IN_HAND_P2, "8-ball: scratch -> opponent gets ball in hand");
      CHECK(!f.m.GetCueBall()->isPocketed && f.Logged("snd:Foul"), "8-ball: cue ball respawned + foul sound");
      CHECK(f.m.foulDisplayCounter == HUD_TEXT_ANIMATION_FRAMES && f.m.g_scratchDisplayCounter == HUD_TEXT_ANIMATION_FRAMES, "8-ball: FOUL + SCRATCH HUD counters"); }
    { Fixture f(EIGHT_BALL_MODE, HUMAN_VS_AI, true); f.m.player1Info = { SOLID, 7, L"Alice" }; f.m.player2Info = { STRIPE, 2, L"Bob" };
      for (int id = 1; id <= 7; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.calledPocketP1 = 2; f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8 }); f.m.lastEightBallPocketIndex = 2; f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == GAME_OVER && f.m.gameOverMessage == L"Alice Wins! ", "8-ball: legal 8 in the called pocket wins");
      CHECK(f.m.g_stats.p1_wins == 1 && f.Logged("save") && f.Logged("snd:Won"), "8-ball: win recorded, stats saved, win sound (vs CPU)"); }
    { Fixture f(EIGHT_BALL_MODE, HUMAN_VS_AI, true); f.m.player1Info = { SOLID, 7, L"Alice" }; f.m.player2Info = { STRIPE, 2, L"Bob" };
      for (int id = 1; id <= 7; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.calledPocketP1 = 2; f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8 }); f.m.lastEightBallPocketIndex = 4; f.r.ProcessShotResults();
      CHECK(f.m.gameOverMessage == L"Bob Wins! (8-Ball in Wrong Pocket)", "8-ball: wrong pocket loses");
      CHECK(f.m.g_stats.ai_wins == 1 && f.m.g_stats.p1_losses == 1 && f.Logged("snd:Loss"), "8-ball: CPU win counted + loss sound"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 3, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8 }); f.m.lastEightBallPocketIndex = 2; f.r.ProcessShotResults();
      CHECK(Has(f.m.gameOverMessage, L"(8-Ball Pocketed Early)") && Has(f.m.gameOverMessage, L"Bob Wins!"), "8-ball: 8 pocketed early loses");
      CHECK(f.m.g_stats.human_vs_human_games == 1, "8-ball: human-vs-human game counted"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 7, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      for (int id = 1; id <= 7; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8 }); f.m.lastEightBallPocketIndex = 2; f.r.ProcessShotResults();
      CHECK(Has(f.m.gameOverMessage, L"(Pocket Not Called)"), "8-ball: pocket must be called"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 7, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      for (int id = 1; id <= 7; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.calledPocketP1 = 2; f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8, 0 }); f.m.lastEightBallPocketIndex = 2; f.r.ProcessShotResults();
      CHECK(Has(f.m.gameOverMessage, L"(Scratched on 8-Ball)"), "8-ball: scratching while sinking the 8 loses"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.firstHitBallIdThisShot = 8; f.Pocket({ 8 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState != GAME_OVER && !f.m.GetBallById(8)->isPocketed && f.m.GetBallById(8)->x == RACK_POS_X, "8-ball: 8 on the break is re-spotted, no game over"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 0, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      f.m.firstHitBallIdThisShot = 12; f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 2 && f.m.currentGameState == BALL_IN_HAND_P2, "8-ball: first contact with the opponent's group is a foul"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 0, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      f.m.firstHitBallIdThisShot = 4; f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 2 && f.m.currentGameState == PLAYER2_TURN, "8-ball: legal miss passes the turn without ball in hand"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.firstHitBallIdThisShot = -1; f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == BALL_IN_HAND_P2, "8-ball: hitting nothing is a foul"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.player1Info = { SOLID, 6, L"Alice" }; f.m.player2Info = { STRIPE, 0, L"Bob" };
      for (int id = 1; id <= 6; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.firstHitBallIdThisShot = 7; f.Pocket({ 7 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == CHOOSING_POCKET_P1 && f.m.calledPocketP1 == 2 && Has(f.m.pocketCallMessage, L"Alice"), "8-ball: clearing the group moves to pocket calling (default pocket 2)"); }
    { Fixture f(EIGHT_BALL_MODE, HUMAN_VS_AI, true); f.m.player1Info = { SOLID, 0, L"Alice" }; f.m.player2Info = { STRIPE, 7, L"Bob" };
      for (int id = 9; id <= 15; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.firstHitBallIdThisShot = 2; f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 2 && f.m.currentGameState == AI_THINKING && f.m.aiTurnPending, "8-ball: CPU on the 8 goes straight to AI_THINKING"); }
    { Fixture f(EIGHT_BALL_MODE, NETWORK_PLAY); f.m.firstHitBallIdThisShot = 3; f.r.ProcessShotResults();
      CHECK(f.Logged("netsync"), "network mode: authoritative state is sent after each shot"); }
}

static void NineBallTests() {
    { Fixture f(NINE_BALL); f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 1; f.Pocket({ 9 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == GAME_OVER && f.m.gameOverMessage == L"Alice Wins! Pocketed the 9-Ball", "9-ball: legal 9 wins"); }
    { Fixture f(NINE_BALL); f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 5; f.Pocket({ 9 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == BALL_IN_HAND_P2 && !f.m.GetBallById(9)->isPocketed && f.m.GetBallById(9)->x == RACK_POS_X, "9-ball: 9 pocketed on a foul is re-spotted and opponent gets ball in hand"); }
    { Fixture f(NINE_BALL); f.m.player1ConsecutiveFouls = 2; f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 4; f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == GAME_OVER && Has(f.m.gameOverMessage, L"3 Consecutive Fouls") && Has(f.m.gameOverMessage, L"Bob"), "9-ball: three consecutive fouls lose"); }
    { Fixture f(NINE_BALL); f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 1; f.m.railHitAfterContact = false; f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == BALL_IN_HAND_P2, "9-ball: legal contact but no pocket and no rail is a foul"); }
    { Fixture f(NINE_BALL); f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 1; f.m.railHitAfterContact = true; f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 2 && f.m.currentGameState == PLAYER2_TURN && f.m.player1ConsecutiveFouls == 0, "9-ball: legal miss with a rail passes the turn"); }
    { Fixture f(NINE_BALL); f.m.isOpeningBreakShot = true; f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 1; f.Pocket({ 2 }); f.r.ProcessShotResults();
      CHECK(f.m.isPushOutAvailable && f.m.currentPlayer == 2, "9-ball: a pocketed break hands the opponent the push-out option"); }
    { Fixture f(NINE_BALL); f.m.lowestBallOnTable = 1; f.m.firstHitBallIdThisShot = 1; f.Pocket({ 1 }); f.r.ProcessShotResults();
      CHECK(f.m.currentPlayer == 1 && f.m.currentGameState == PLAYER1_TURN && f.m.lowestBallOnTable == 2, "9-ball: pocketing continues the turn and advances the lowest ball"); }
}

static void StraightPoolTests() {
    { Fixture f(STRAIGHT_POOL); f.m.targetScoreStraightPool = 5; f.m.player1StraightPoolScore = 4; f.m.firstHitBallIdThisShot = 2; f.Pocket({ 2 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == GAME_OVER && f.m.gameOverMessage == L"Alice Wins! Reached Target Score", "straight pool: reaching the target wins"); }
    { Fixture f(STRAIGHT_POOL); f.m.targetScoreStraightPool = 50; f.m.firstHitBallIdThisShot = 2;
      for (int id = 1; id <= 13; ++id) f.m.GetBallById(id)->isPocketed = true;
      f.m.ballsOnTableCount = 2; f.m.pocketedThisTurn.clear(); f.Pocket({ 14 }); f.r.ProcessShotResults();
      int up = 0; for (auto& b : f.m.balls) if (b.id != 0 && !b.isPocketed) ++up;
      CHECK(f.m.ballsOnTableCount == 15 && up == 15 && f.Logged("snd:Rack"), "straight pool: re-rack when one ball is left");
      CHECK(f.m.player1StraightPoolScore == 1 && f.m.currentGameState == PLAYER1_TURN, "straight pool: shooter keeps the table and scores"); }
}

static void PracticeAndRackTests() {
    { Fixture f(EIGHT_BALL_MODE); f.m.g_isPracticeMode = true; f.m.ballsOnTableCount = 1;
      for (auto& b : f.m.balls) if (b.id > 1) b.isPocketed = true;
      f.m.pocketedThisTurn = { 1 }; f.m.GetBallById(1)->isPocketed = true; f.m.firstHitBallIdThisShot = 1; f.r.ProcessShotResults();
      int up = 0; for (auto& b : f.m.balls) if (b.id != 0 && !b.isPocketed) ++up;
      CHECK(up == 15 && f.m.currentGameState == PRE_BREAK_PLACEMENT && f.m.isOpeningBreakShot && f.m.currentPlayer == 1, "practice: clearing the table re-racks and returns to break placement");
      CHECK(!f.m.foulCommitted && f.m.player1Info.assignedType == NONE, "practice: groups reset on re-rack"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.g_isPracticeMode = true; f.m.ballsOnTableCount = 14; f.Pocket({ 0 }); f.r.ProcessShotResults();
      CHECK(f.m.currentGameState == BALL_IN_HAND_P1 && !f.Logged("snd:Foul"), "practice: scratch just returns the cue ball (no foul)"); }
    // racks
    { Fixture f(EIGHT_BALL_MODE); f.r.InitGame(false);
      CHECK(f.m.balls.size() == 16 && f.m.balls[0].id == 0 && f.m.currentGameState == PRE_BREAK_PLACEMENT && f.m.isOpeningBreakShot, "8-ball rack: 16 balls, break placement");
      bool ok = true; for (size_t i = 0; i < f.m.balls.size(); ++i) for (size_t j = i + 1; j < f.m.balls.size(); ++j)
          if (GetDistanceSq(f.m.balls[i].x, f.m.balls[i].y, f.m.balls[j].x, f.m.balls[j].y) < (2 * BALL_RADIUS) * (2 * BALL_RADIUS) - 1.0f) ok = false;   // original 0.866 spacing overlaps by ~0.0005px by design
      CHECK(ok, "8-ball rack: no overlapping balls");
      const float spX = BALL_RADIUS * 2 * 0.866f;
      CHECK(std::fabs(f.m.GetBallById(8)->x - (RACK_POS_X + 2 * spX)) < 1e-3f && std::fabs(f.m.GetBallById(8)->y - RACK_POS_Y) < 1e-3f, "8-ball rack: the 8 sits in the centre of the third row"); }
    { Fixture f(NINE_BALL); f.r.InitGame(false);
      CHECK(f.m.balls.size() == 10 && f.m.ballsOnTableCount == 9 && f.m.lowestBallOnTable == 1, "9-ball rack: 10 balls, count 9");
      CHECK(f.m.GetBallById(1)->x == RACK_POS_X && f.m.GetBallById(9)->y == RACK_POS_Y, "9-ball rack: 1 at the apex, 9 in the centre"); }
    { Fixture f(STRAIGHT_POOL); f.r.InitGame(false); CHECK(f.m.balls.size() == 16 && f.m.ballsOnTableCount == 15, "straight pool rack: 15 object balls"); }
    { Fixture f(EIGHT_BALL_MODE, HUMAN_VS_AI, true); f.m.openingBreakMode = CPU_BREAK; f.r.InitGame(false);
      CHECK(f.m.currentPlayer == 2 && f.m.aiTurnPending && f.m.currentGameState == PRE_BREAK_PLACEMENT, "break mode CPU: AI breaks");
      f.m.openingBreakMode = P1_BREAK; f.r.InitGame(false); CHECK(f.m.currentPlayer == 1 && !f.m.aiTurnPending, "break mode P1: human breaks");
      f.m.openingBreakMode = FLIP_COIN_BREAK; int p1 = 0, p2 = 0; for (int i = 0; i < 60; ++i) { f.r.InitGame(false); (f.m.currentPlayer == 1 ? p1 : p2)++; }
      CHECK(p1 > 5 && p2 > 5, "break mode flip-coin: both players break sometimes"); }
    { Fixture f(EIGHT_BALL_MODE, NETWORK_PLAY); f.ev.host = true; f.r.InitGame(false); CHECK(f.m.currentPlayer == 1, "network: host breaks");
      f.ev.host = false; f.r.InitGame(false); CHECK(f.m.currentPlayer == 2, "network: client is player 2"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.g_isPracticeMode = true; f.m.g_player1Name = L"Solo"; f.m.isPlayer2AI = true; f.r.InitGame(false);
      CHECK(f.m.gameMode == HUMAN_VS_HUMAN && !f.m.isPlayer2AI && f.m.player1Info.name == L"Solo" && f.m.player2Info.name.empty(), "practice: InitGame forces a 1-player game"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.g_isDemoMode = true; f.r.InitGame(false); CHECK(f.m.aiTurnPending, "demo mode: AI starts immediately"); }
    { Fixture f(EIGHT_BALL_MODE); f.m.GetBallById(8)->isPocketed = true; f.m.currentPlayer = 1; f.m.currentGameType = EIGHT_BALL_MODE;
      f.m.player1Info = { SOLID, 7, L"" }; f.m.player2Info = { STRIPE, 0, L"" };
      Ball solid = *f.m.GetBallById(3), eight = *f.m.GetBallById(8), stripe = *f.m.GetBallById(12);
      CHECK(!f.r.IsWrongTargetForCurrentPlayer(&solid) && f.r.IsWrongTargetForCurrentPlayer(&stripe), "IsWrongTarget: own group ok, opponent group wrong");
      f.m.player1Info.ballsPocketedCount = 7; CHECK(!f.r.IsWrongTargetForCurrentPlayer(&eight), "IsWrongTarget: the 8 is right once the group is cleared"); }
}

// =============================================================================
//  3) GameController: AI scheduling + shot loop + full-game playouts
// =============================================================================
struct StubAI : IAIController {
    GameController* g = nullptr; std::vector<std::string> calls;
    void AIMakeDecision() override { calls.push_back("decide"); }
    void AIPlaceCueBall() override { calls.push_back("place"); }
    void AIBreakShot() override { calls.push_back("break"); }
};

static void ControllerTests() {
    { GameController g; EvLog ev; StubAI ai; g.SetEvents(&ev); g.SetAI(&ai);
      g.model.isPlayer2AI = true; g.model.gameMode = HUMAN_VS_AI; g.rules.InitGame(false); ev.log.clear();
      g.model.isOpeningBreakShot = false; g.model.currentPlayer = 2; g.model.currentGameState = PLAYER2_TURN; g.model.aiTurnPending = true;
      g.Update();
      CHECK((ai.calls == std::vector<std::string>{ "decide" }) && g.model.currentGameState == AI_THINKING && !g.model.aiTurnPending, "controller: AI turn -> AI_THINKING, AIMakeDecision once");
      ai.calls.clear(); g.model.currentGameState = BALL_IN_HAND_P2; g.model.aiTurnPending = true; g.Update();
      CHECK((ai.calls == std::vector<std::string>{ "place", "decide" }), "controller: ball in hand -> place cue ball, then decide");
      ai.calls.clear(); g.model.currentGameState = PRE_BREAK_PLACEMENT; g.model.isOpeningBreakShot = true; g.model.aiTurnPending = true; g.Update();
      CHECK((ai.calls == std::vector<std::string>{ "break" }), "controller: opening break -> AIBreakShot");
      ai.calls.clear(); g.model.isOpeningBreakShot = false; g.model.currentGameState = CHOOSING_POCKET_P2; g.model.aiTurnPending = false; g.Update();
      CHECK(g.model.currentGameState == AI_THINKING && g.model.aiTurnPending && ai.calls.empty(), "controller: CHOOSING_POCKET for the CPU re-arms AI_THINKING");
      // shot display countdown then fire
      g.model.currentGameState = AI_THINKING; g.model.aiTurnPending = false; g.model.aiIsDisplayingAim = true; g.model.aiAimDisplayFramesLeft = 2;
      g.model.aiPlannedShotDetails = { 0.0f, 9.0f, 0.0f, 0.0f, true }; g.model.GetCueBall()->vx = g.model.GetCueBall()->vy = 0;
      g.Update(); CHECK(g.model.aiIsDisplayingAim && g.model.currentGameState == AI_THINKING, "controller: AI aim is displayed for the planned number of frames");
      ev.log.clear(); g.Update();
      CHECK(g.model.currentGameState == SHOT_IN_PROGRESS && std::fabs(g.model.GetCueBall()->vx - 9.0f) < 1e-4f && !g.model.aiPlannedShotDetails.isValid, "controller: planned shot is fired after the display time");
      CHECK(!ev.log.empty() && ev.log[0] == "snd:Cue", "controller: cue sound on the CPU shot"); }
    { GameController g; EvLog ev; g.SetEvents(&ev);
      g.rules.InitGame(false); g.model.isOpeningBreakShot = false; g.model.currentGameState = PLAYER1_TURN;
      g.physics.ApplyShot(12.0f, 0.0f, 0, 0); g.model.currentGameState = SHOT_IN_PROGRESS; g.model.pocketedThisTurn.clear(); ev.log.clear();
      int frames = 0; while (g.model.currentGameState == SHOT_IN_PROGRESS && frames < 6000) { g.Update(); ++frames; }
      CHECK(frames > 5 && frames < 6000 && g.model.currentGameState != SHOT_IN_PROGRESS, "controller: a shot plays out and is scored when the balls stop");
      bool anyHit = false; for (auto& e : ev.log) if (e == "snd:Hit") anyHit = true; CHECK(anyHit, "controller: collision sounds are produced while the balls roll"); }
    { GameController g; EvLog ev; g.SetEvents(&ev);
      g.rules.InitGame(false); g.model.isOpeningBreakShot = false; g.model.currentGameState = PLAYER1_TURN;
      g.physics.ApplyShot(15.0f, 0.0f, 0, 0); g.model.currentGameState = SHOT_IN_PROGRESS; g.model.pocketedThisTurn.clear(); ev.log.clear();
      g.SkipCurrentShot();
      bool noise = false; for (auto& e : ev.log) if (e == "snd:Hit" || e == "snd:Wall" || e == "snd:Pocket") noise = true;
      CHECK(!noise && g.model.currentGameState != SHOT_IN_PROGRESS && !g.model.g_soundEffectsMuted, "SkipCurrentShot: silent fast-forward, scored, mute flag restored"); }
}

// A tiny random "player" + CPU used to drive whole games through the controller
struct BotAI : IAIController {
    GameController* g = nullptr; std::mt19937* rng = nullptr;
    void PlaceCue(bool behind) {
        GameModel& m = g->model; Ball* c = m.GetCueBall();
        for (int t = 0; t < 400; ++t) {
            float x = std::uniform_real_distribution<float>(TABLE_LEFT + 30, behind ? HEADSTRING_X - 5 : TABLE_RIGHT - 30)(*rng);
            float y = std::uniform_real_distribution<float>(TABLE_TOP + 30, TABLE_BOTTOM - 30)(*rng);
            if (m.IsValidCueBallPosition(x, y, behind)) { c->x = x; c->y = y; c->vx = c->vy = 0; c->isPocketed = false; return; }
        }
    }
    void Plan() {
        GameModel& m = g->model;
        if (m.currentGameState == CHOOSING_POCKET_P1 || m.currentGameState == CHOOSING_POCKET_P2) {
            int p = std::uniform_int_distribution<int>(0, 5)(*rng);
            (m.currentPlayer == 1 ? m.calledPocketP1 : m.calledPocketP2) = p;
        }
        std::vector<Ball*> t; for (auto& b : m.balls) if (b.id != 0 && !b.isPocketed) t.push_back(&b);
        Ball* c = m.GetCueBall(); float ang = 0;
        if (!t.empty() && c) { Ball* b = t[std::uniform_int_distribution<size_t>(0, t.size() - 1)(*rng)]; ang = std::atan2(b->y - c->y, b->x - c->x); }
        m.aiPlannedShotDetails = { ang, std::uniform_real_distribution<float>(3.f, 15.f)(*rng), 0.f, 0.f, true };
        m.aiIsDisplayingAim = true; m.aiAimDisplayFramesLeft = 2;
    }
    void AIMakeDecision() override { Plan(); }
    void AIPlaceCueBall() override { PlaceCue(false); }
    void AIBreakShot() override { PlaceCue(true); m_planBreak(); }
    void m_planBreak() { g->model.currentGameState = AI_THINKING; Plan(); }
};

struct PlayoutStats { int games = 0, finished = 0, shots = 0, fouls = 0, invariantViolations = 0; };

static void CheckInvariants(const GameModel& m, PlayoutStats& s, const char* where) {
    bool ok = true; int cues = 0;
    for (auto& b : m.balls) {
        if (b.id == 0) ++cues;
        if (b.isPocketed) continue;
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.vx) || !std::isfinite(b.vy)) ok = false;
        if (b.x < TABLE_LEFT - 1 || b.x > TABLE_RIGHT + 1 || b.y < TABLE_TOP - 1 || b.y > TABLE_BOTTOM + 1) ok = false;
    }
    if (cues != 1) ok = false;
    if (m.currentPlayer != 1 && m.currentPlayer != 2) ok = false;
    if (m.currentGameState == GAME_OVER && m.gameOverMessage.empty()) ok = false;
    if (m.ballsOnTableCount > 15) ok = false;
    if (!ok) { ++s.invariantViolations; if (s.invariantViolations < 4) printf("  invariant violated (%s) state=%d\n", where, (int)m.currentGameState); }
}

static PlayoutStats Playout(GameType gt, GameMode gm, bool ai, int games, unsigned seed, bool practice = false) {
    PlayoutStats s; std::mt19937 rng(seed);
    for (int gi = 0; gi < games; ++gi) {
        GameController g; EvLog ev; BotAI bot; bot.g = &g; bot.rng = &rng; g.SetEvents(&ev); g.SetAI(&bot);
        g.model.currentGameType = gt; g.model.gameMode = gm; g.model.isPlayer2AI = ai; g.model.g_isPracticeMode = practice;
        g.model.targetScoreStraightPool = 6; g.model.openingBreakMode = FLIP_COIN_BREAK;
        g.rules.SeedRng(seed + gi); std::srand(seed + gi); g.rules.InitGame(false);
        ++s.games;
        for (int shot = 0; shot < 260 && g.model.currentGameState != GAME_OVER; ++shot) {
            GameModel& m = g.model;
            bool cpuTurn = ai && m.currentPlayer == 2;
            // a human-side driver, mimicking what the mouse UI does between shots
            int guard = 0;
            while (m.currentGameState != GAME_OVER && m.currentGameState != SHOT_IN_PROGRESS && guard++ < 50) {
                if (cpuTurn) { g.Update(); if (m.currentGameState == AI_THINKING && !m.aiTurnPending && !m.aiIsDisplayingAim) { bot.Plan(); } }
                else {
                    GameState st = m.currentGameState;
                    if (st == PRE_BREAK_PLACEMENT || st == BALL_IN_HAND_P1 || st == BALL_IN_HAND_P2) {
                        bot.PlaceCue(st == PRE_BREAK_PLACEMENT && m.isOpeningBreakShot);
                        m.currentGameState = m.currentPlayer == 1 ? PLAYER1_TURN : PLAYER2_TURN;
                    } else if (st == CHOOSING_POCKET_P1 || st == CHOOSING_POCKET_P2) {
                        (m.currentPlayer == 1 ? m.calledPocketP1 : m.calledPocketP2) = std::uniform_int_distribution<int>(0, 5)(rng);
                        m.currentGameState = m.currentPlayer == 1 ? PLAYER1_TURN : PLAYER2_TURN;
                    } else {
                        bot.Plan(); m.aiIsDisplayingAim = false;
                        g.physics.ApplyShot(m.aiPlannedShotDetails.power, m.aiPlannedShotDetails.angle, 0, 0);
                        m.firstHitBallIdThisShot = -1; m.firstHitTimeThisShot = -1; m.cueHitObjectBallThisShot = false; m.railHitAfterContact = false;
                        m.currentGameState = SHOT_IN_PROGRESS; m.foulCommitted = false; m.pocketedThisTurn.clear();
                    }
                }
                CheckInvariants(m, s, "pre-shot");
            }
            int frames = 0;
            while (m.currentGameState == SHOT_IN_PROGRESS && frames++ < 7000) g.Update();
            ++s.shots;
            if (frames >= 7000) { ++s.invariantViolations; printf("  shot never settled\n"); break; }
            for (auto& e : ev.log) if (e == "snd:Foul") { ++s.fouls; break; }
            ev.log.clear();
            CheckInvariants(m, s, "post-shot");
        }
        if (g.model.currentGameState == GAME_OVER) ++s.finished;
    }
    return s;
}

static void PlayoutTests() {
    struct Cfg { const char* name; GameType gt; GameMode gm; bool ai; bool practice; };
    const Cfg cfgs[] = {
        { "8-ball  human vs human", EIGHT_BALL_MODE, HUMAN_VS_HUMAN, false, false },
        { "8-ball  human vs CPU  ", EIGHT_BALL_MODE, HUMAN_VS_AI, true, false },
        { "9-ball  human vs human", NINE_BALL, HUMAN_VS_HUMAN, false, false },
        { "9-ball  human vs CPU  ", NINE_BALL, HUMAN_VS_AI, true, false },
        { "straight pool 2P      ", STRAIGHT_POOL, HUMAN_VS_HUMAN, false, false },
        { "straight pool vs CPU  ", STRAIGHT_POOL, HUMAN_VS_AI, true, false },
        { "8-ball practice       ", EIGHT_BALL_MODE, HUMAN_VS_HUMAN, false, true },
        { "9-ball practice       ", NINE_BALL, HUMAN_VS_HUMAN, false, true },
    };
    int totalViol = 0;
    for (const Cfg& c : cfgs) {
        PlayoutStats s = Playout(c.gt, c.gm, c.ai, c.practice ? 12 : 30, 99u, c.practice);
        printf("playout %s: %2d games, %2d finished, %5d shots, %4d fouls, %d invariant violations\n", c.name, s.games, s.finished, s.shots, s.fouls, s.invariantViolations);
        totalViol += s.invariantViolations;
        if (!c.practice) CHECK(s.finished >= s.games / 2, "playout: most random games reach a legal ending");
        CHECK(s.shots > 0, "playout: shots were played");
    }
    CHECK(totalViol == 0, "playouts: no invariant violation in any full game (positions finite & on table, one cue ball, valid player/state)");
}

int main() {
    printf("== Stage 3 Rules tests ==\n");
    DifferentialTests();
    EightBallTests(); NineBallTests(); StraightPoolTests(); PracticeAndRackTests();
    ControllerTests(); PlayoutTests();
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
