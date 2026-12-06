// =============================================================================
//  AITests.cpp - Stage 3b tests for AI/AIPlayer
//    g++ -std=c++20 -I. Tests/AITests.cpp AI/*.cpp Core/*.cpp -o ai_tests && ./ai_tests
//  1) Differential: your ORIGINAL AI code (verbatim) vs pool::AIPlayer on random table states.
//     Shot lists, scores, planned shots, cue-ball placement and the break must match exactly.
//  2) CPU-vs-CPU games through GameController (demo mode) for all game types and difficulties.
// =============================================================================
#include "AI/AIPlayer.h"
#include "Core/GameController.h"
#include "Core/Geometry2D.h"
#include "Tests/TestSupport.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace pool;
using testsupport::DiffState;

static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)

// =============================================================================
//  ORIGINAL AI code with the original global names mapped onto a GameModel
// =============================================================================
namespace orig {
using namespace pool;
using D2D1_POINT_2F = gfx::Vec2;
namespace D2D1 { inline gfx::Vec2 Point2F(float x, float y) { return gfx::Vec2(x, y); } }

using std::isfinite;
GameModel* M = nullptr;
bool g_netConnected = true, g_netAuthDone = true;
enum { IDR_WAV_CUE = 120, IDR_WAV_POCKET = 121, IDR_WAV_WALL = 122, IDR_WAV_HIT = 123, IDR_WAV_RACK = 124,
       IDR_WAV_WON = 125, IDR_WAV_LOSS = 126, IDR_WAV_FOUL = 127 };
void PlayGameSound(int) {}
void SaveSettings() {}
void NetSendStateSync() {}
void ReRackPracticeMode() {}
Ball* GetBallById(int id) { return M->GetBallById(id); }
Ball* GetCueBall() { return M->GetCueBall(); }
bool IsPlayerOnEightBall(int p) { return M->IsPlayerOnEightBall(p); }
void UpdateLowestBall() { M->UpdateLowestBall(); }
void RespawnCueBall(bool b) { M->RespawnCueBall(b); }
bool AreBallsMoving() { return M->AreBallsMoving(); }
bool IsValidCueBallPosition(float x, float y, bool h) { return M->IsValidCueBallPosition(x, y, h); }
float GetDistanceToNearestRail(float x, float y) { return Table::DistanceToNearestRail(x, y); }

// rules prototypes (originals were forward-declared at the top of the source)
void ProcessShotResults(); bool AssignPlayerBallTypes(BallType firstPocketedType, bool creditShooter = true);
void RecountEightBallGroupProgressFromTable(); void FinalizeGame(int winner, int loser, const std::wstring& reason);
void CheckGameOverConditions(bool eightBallPocketed, bool cueBallPocketed); void SwitchTurns();
void CheckAndTransitionToPocketChoice(int playerID); void RespawnBall(int ballId);
void HandleCheatDropPocket(Ball* b, int p); void ReRackStraightPool(); bool IsWrongTargetForCurrentPlayer(const Ball* ball);
// AI prototypes (with the original default arguments)
struct AIShotInfo;
AIShotInfo AIFindBestShot_8Ball(); AIShotInfo AIFindBestShot_StraightPool(); AIShotInfo AIFindBestShot_NineBall();
std::vector<AIShotInfo> AIFindAllShots_8Ball(); std::vector<AIShotInfo> AIFindAllShots_StraightPool(); std::vector<AIShotInfo> AIFindAllShots_NineBall();
void AIMakeDecision(); void AIPlaceCueBall(); void AIBreakShot();
void AIFindBankShots(Ball* targetBall, std::vector<AIShotInfo>& possibleShots);
AIShotInfo EvaluateShot_8Ball(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath = false);
AIShotInfo EvaluateShot_StraightPool(Ball* targetBall, int pocketIndex, bool isBank, bool relaxedPath = false);
AIShotInfo EvaluateShot_NineBall(Ball* targetBall, int pocketIndex, bool isBank, bool isCombo, bool relaxedPath = false);
float EvaluateTableState_StraightPool(Ball* cueBall);
bool IsPathClear(D2D1_POINT_2F start, D2D1_POINT_2F end, int ignoredBallId1, int ignoredBallId2, float clearanceMult = 2.02f);
Ball* FindFirstHitBall(D2D1_POINT_2F start, float angle, float& hitDistSq);
float CalculateShotPower(float cueToGhostDist, float targetToPocketDist, bool isBank);
D2D1_POINT_2F CalculateGhostBallPos(Ball* targetBall, D2D1_POINT_2F pocketPos);
bool IsValidAIAimAngle(float angle);
D2D1_POINT_2F GetPocketAimTarget(int p);
D2D1_POINT_2F ComputeAdaptiveAimTarget(int pocketIndex, Ball* targetBall, Ball* cueBall);
float EvaluateTableState(int player, Ball* cueBall);
float EvaluateTableState_NineBall(Ball* cueBall);

#include "Tests/OrigAIMacros.inc"
#include "Tests/OriginalRulesReference.inc"
#include "Tests/OriginalAIReference.inc"
#include "Tests/OrigAIMacrosUndef.inc"
} // namespace orig

// =============================================================================
//  random but realistic table states
// =============================================================================
struct Gen {
    std::mt19937 rng;
    explicit Gen(unsigned s) : rng(s) {}
    int I(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }
    float F(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }
    bool B(int pct = 50) { return I(0, 99) < pct; }

    bool Free(const GameModel& m, float x, float y) {
        for (auto& b : m.balls) if (!b.isPocketed && GetDistanceSq(x, y, b.x, b.y) < 24.f * 24.f) return false;
        return true;
    }
    GameModel Model(GameType gt, bool forBreak = false) {
        GameModel m; m.currentGameType = gt;
        m.aiDifficulty = AIDifficulty(I(0, 2)); m.gameMode = HUMAN_VS_AI; m.isPlayer2AI = true;
        m.g_isDemoMode = B(10); m.currentPlayer = B(75) ? 2 : 1;
        m.player1Info.name = L"P1"; m.player2Info.name = L"CPU";
        int nObj = gt == NINE_BALL ? 9 : 15;
        m.balls.clear();
        m.balls.push_back(Ball{ 0, CUE_BALL, 0, 0, 0, 0, GetBallColor(0), false, 0, 0 });
        for (int id = 1; id <= nObj; ++id)
            m.balls.push_back(Ball{ id, id == 8 ? EIGHT_BALL : id < 8 ? SOLID : STRIPE, 0, 0, 0, 0, GetBallColor(id), false, 0, 0 });
        if (forBreak) { Rules r(m); m.currentGameType = gt; r.InitGame(false); m.aiDifficulty = AIDifficulty(I(0, 2)); m.isPlayer2AI = true; m.currentPlayer = 2; return m; }
        int remaining = I(2, nObj);
        std::vector<int> order; for (int id = 1; id <= nObj; ++id) order.push_back(id);
        std::shuffle(order.begin(), order.end(), rng);
        for (int k = 0; k < (int)order.size(); ++k) {
            Ball* b = m.GetBallById(order[k]);
            if (k >= remaining) { b->isPocketed = true; continue; }
            for (int t = 0; t < 300; ++t) {
                float x = F(TABLE_LEFT + 40, TABLE_RIGHT - 40), y = F(TABLE_TOP + 40, TABLE_BOTTOM - 40);
                if (Free(m, x, y)) { b->x = x; b->y = y; break; }
            }
        }
        Ball* c = m.GetCueBall();
        for (int t = 0; t < 500; ++t) {
            float x = F(TABLE_LEFT + 40, TABLE_RIGHT - 40), y = F(TABLE_TOP + 40, TABLE_BOTTOM - 40);
            if (Free(m, x, y)) { c->x = x; c->y = y; break; }
        }
        if (gt == EIGHT_BALL_MODE && B(75)) {
            BallType t = B() ? SOLID : STRIPE;
            m.player1Info.assignedType = t; m.player2Info.assignedType = (t == SOLID) ? STRIPE : SOLID;
            int p1 = 0, p2 = 0;
            for (auto& b : m.balls) if (b.isPocketed && b.id > 0 && b.id != 8) (b.type == m.player1Info.assignedType ? p1 : p2)++;
            m.player1Info.ballsPocketedCount = p1; m.player2Info.ballsPocketedCount = p2;
        }
        m.ballsOnTableCount = remaining;
        m.lowestBallOnTable = 9; for (int id = 9; id >= 1; --id) { const Ball* b = m.GetBallById(id); if (b && !b->isPocketed) m.lowestBallOnTable = id; }
        m.isPushOutAvailable = B(15); m.isPushOutShot = false;
        m.calledPocketP1 = I(-1, 5); m.calledPocketP2 = I(-1, 5);
        m.isOpeningBreakShot = false;
        static const GameState st[] = { PLAYER2_TURN, AI_THINKING, BALL_IN_HAND_P2, CHOOSING_POCKET_P2, PLAYER1_TURN };
        m.currentGameState = st[I(0, 4)];
        return m;
    }
};

static bool SameShot(const orig::AIShotInfo& o, const AIShotInfo& n) {
    return o.possible == n.possible && (o.targetBall ? o.targetBall->id : -1) == (n.targetBall ? n.targetBall->id : -1) &&
           o.pocketIndex == n.pocketIndex && o.ghostBallPos.x == n.ghostBallPos.x && o.ghostBallPos.y == n.ghostBallPos.y &&
           o.predictedCueEndPos.x == n.predictedCueEndPos.x && o.predictedCueEndPos.y == n.predictedCueEndPos.y &&
           o.angle == n.angle && o.power == n.power && o.score == n.score && o.spinX == n.spinX && o.spinY == n.spinY &&
           o.isBankShot == n.isBankShot && o.involves8Ball == n.involves8Ball;
}
static bool SameShots(const std::vector<orig::AIShotInfo>& o, const std::vector<AIShotInfo>& n) {
    if (o.size() != n.size()) return false;
    for (size_t i = 0; i < o.size(); ++i) if (!SameShot(o[i], n[i])) return false;
    return true;
}

struct Pair {
    GameModel A, B; Rules rules; AIPlayer ai;
    explicit Pair(const GameModel& s) : A(s), B(s), rules(B), ai(B, rules) { rules.SeedRng(1); orig::M = &A; }
};

static int g_shown = 0;
static void Report(const char* name, int i, const char* what) { if (g_shown < 8) { printf("  [%s #%d] %s\n", name, i, what); ++g_shown; } }

static void DifferentialTests() {
    long total = 0, bad = 0;
    auto row = [&](const char* name, int cases, int mism) { total += cases; bad += mism; printf("differential %-30s %5d random states, %d mismatches\n", name, cases, mism); };
    static const GameType types[3] = { EIGHT_BALL_MODE, NINE_BALL, STRAIGHT_POOL };

    { int mism = 0, N = 900;
      for (int i = 0; i < N; ++i) { Gen g(10 + i); GameType gt = types[i % 3]; Pair p(g.Model(gt));
        std::srand(i); std::vector<orig::AIShotInfo> o = gt == EIGHT_BALL_MODE ? orig::AIFindAllShots_8Ball() : gt == NINE_BALL ? orig::AIFindAllShots_NineBall() : orig::AIFindAllShots_StraightPool();
        std::srand(i); std::vector<AIShotInfo> n = gt == EIGHT_BALL_MODE ? p.ai.AIFindAllShots_8Ball() : gt == NINE_BALL ? p.ai.AIFindAllShots_NineBall() : p.ai.AIFindAllShots_StraightPool();
        if (!SameShots(o, n)) { ++mism; Report("AIFindAllShots", i, "shot lists differ"); } }
      row("AIFindAllShots_*", N, mism); }
    { int mism = 0, N = 900;
      for (int i = 0; i < N; ++i) { Gen g(20 + i); GameType gt = types[i % 3]; Pair p(g.Model(gt));
        std::srand(i); orig::AIShotInfo o = gt == EIGHT_BALL_MODE ? orig::AIFindBestShot_8Ball() : gt == NINE_BALL ? orig::AIFindBestShot_NineBall() : orig::AIFindBestShot_StraightPool();
        std::srand(i); AIShotInfo n = gt == EIGHT_BALL_MODE ? p.ai.AIFindBestShot_8Ball() : gt == NINE_BALL ? p.ai.AIFindBestShot_NineBall() : p.ai.AIFindBestShot_StraightPool();
        if (!SameShot(o, n)) { ++mism; Report("AIFindBestShot", i, "best shot differs"); } }
      row("AIFindBestShot_*", N, mism); }
    { int mism = 0, N = 1500; int planned = 0;
      for (int i = 0; i < N; ++i) { Gen g(30 + i); GameType gt = types[i % 3]; Pair p(g.Model(gt));
        std::srand(i); orig::AIMakeDecision(); std::srand(i); p.ai.AIMakeDecision();
        if (p.A.aiPlannedShotDetails.isValid) ++planned;
        if (const char* d = DiffState(p.A, p.B)) { ++mism; Report("AIMakeDecision", i, d); } }
      row("AIMakeDecision", N, mism); printf("   (%d of %d decisions produced a planned shot)\n", planned, N); }
    { int mism = 0, N = 1200;
      for (int i = 0; i < N; ++i) { Gen g(40 + i); GameType gt = types[i % 3]; GameModel s = g.Model(gt); s.currentGameState = BALL_IN_HAND_P2; s.currentPlayer = 2; Pair p(s);
        std::srand(i); orig::AIPlaceCueBall(); std::srand(i); p.ai.AIPlaceCueBall();
        if (const char* d = DiffState(p.A, p.B)) { ++mism; Report("AIPlaceCueBall", i, d); } }
      row("AIPlaceCueBall", N, mism); }
    { int mism = 0, N = 600;
      for (int i = 0; i < N; ++i) { Gen g(50 + i); GameType gt = types[i % 3]; Pair p(g.Model(gt, true));
        std::srand(i); orig::AIBreakShot(); std::srand(i); p.ai.AIBreakShot();
        if (const char* d = DiffState(p.A, p.B)) { ++mism; Report("AIBreakShot", i, d); } }
      row("AIBreakShot", N, mism); }
    { int mism = 0, N = 3000;                                       // helper functions with random arguments
      for (int i = 0; i < N; ++i) { Gen g(60 + i); GameType gt = types[i % 3]; Pair p(g.Model(gt));
        int pk = g.I(0, 5); float ang = g.F(-7.f, 7.f);
        gfx::Vec2 s(g.F(TABLE_LEFT, TABLE_RIGHT), g.F(TABLE_TOP, TABLE_BOTTOM)), e(g.F(TABLE_LEFT, TABLE_RIGHT), g.F(TABLE_TOP, TABLE_BOTTOM));
        Ball* ob = nullptr; Ball* nb = nullptr; for (auto& b : p.A.balls) if (b.id != 0 && !b.isPocketed) { ob = &b; break; }
        for (auto& b : p.B.balls) if (b.id != 0 && !b.isPocketed) { nb = &b; break; }
        bool ok = true;
        { auto a = orig::GetPocketAimTarget(pk); auto b = p.ai.GetPocketAimTarget(pk); ok &= a.x == b.x && a.y == b.y; }
        ok &= orig::IsValidAIAimAngle(ang) == p.ai.IsValidAIAimAngle(ang);
        { float cd = g.F(10, 700), td = g.F(10, 500); bool bk = g.B(); ok &= orig::CalculateShotPower(cd, td, bk) == p.ai.CalculateShotPower(cd, td, bk); }
        { int i1 = g.I(0, 15), i2 = g.I(0, 15); float cm = g.F(1.5f, 2.6f);
          ok &= orig::IsPathClear(s, e, i1, i2, cm) == p.ai.IsPathClear(s, e, i1, i2, cm); }
        { float d1 = 0, d2 = 0; Ball* fo = orig::FindFirstHitBall(s, ang, d1); Ball* fn = p.ai.FindFirstHitBall(s, ang, d2);
          ok &= (fo ? fo->id : -1) == (fn ? fn->id : -1) && d1 == d2; }
        if (ob && nb) {
            { auto a = orig::CalculateGhostBallPos(ob, pocketPositions[pk]); auto b = p.ai.CalculateGhostBallPos(nb, pocketPositions[pk]); ok &= a.x == b.x && a.y == b.y; }
            { auto a = orig::ComputeAdaptiveAimTarget(pk, ob, p.A.GetCueBall()); auto b = p.ai.ComputeAdaptiveAimTarget(pk, nb, p.B.GetCueBall()); ok &= a.x == b.x && a.y == b.y; }
            bool bank = g.B();
            { bool rp = g.B(); orig::AIShotInfo a; AIShotInfo b;
              if (gt == EIGHT_BALL_MODE) { a = orig::EvaluateShot_8Ball(ob, pk, bank, rp); b = p.ai.EvaluateShot_8Ball(nb, pk, bank, rp); }
              else if (gt == NINE_BALL) { bool cb = g.B(); a = orig::EvaluateShot_NineBall(ob, pk, bank, cb, rp); b = p.ai.EvaluateShot_NineBall(nb, pk, bank, cb, rp); }
              else { a = orig::EvaluateShot_StraightPool(ob, pk, bank, rp); b = p.ai.EvaluateShot_StraightPool(nb, pk, bank, rp); }
              ok &= SameShot(a, b); }
        }
        { int pl = g.I(1, 2);
          ok &= orig::EvaluateTableState(pl, p.A.GetCueBall()) == p.ai.EvaluateTableState(pl, p.B.GetCueBall());
          ok &= orig::EvaluateTableState_StraightPool(p.A.GetCueBall()) == p.ai.EvaluateTableState_StraightPool(p.B.GetCueBall());
          ok &= orig::EvaluateTableState_NineBall(p.A.GetCueBall()) == p.ai.EvaluateTableState_NineBall(p.B.GetCueBall()); }
        if (!ok) { ++mism; Report("helpers", i, "a helper result differs"); } }
      row("helpers (aim, path, power, eval)", N, mism); }
    printf("differential TOTAL: %ld random states compared against your original AI code, %ld mismatches\n", total, bad);
    CHECK(bad == 0, "AIPlayer is behaviourally identical to the original AI code");
}

// =============================================================================
//  2) CPU vs CPU games through GameController (demo mode drives BOTH players with the AI)
// =============================================================================
struct DemoStats { int games = 0, finished = 0, frames = 0, shots = 0, pocketed = 0, fouls = 0, violations = 0; };

static void Invariants(const GameModel& m, DemoStats& s) {
    bool ok = true; int cues = 0;
    for (auto& b : m.balls) {
        if (b.id == 0) ++cues;
        if (b.isPocketed) continue;
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.vx) || !std::isfinite(b.vy)) ok = false;
        if (b.x < TABLE_LEFT - 1 || b.x > TABLE_RIGHT + 1 || b.y < TABLE_TOP - 1 || b.y > TABLE_BOTTOM + 1) ok = false;
    }
    if (cues != 1 || (m.currentPlayer != 1 && m.currentPlayer != 2)) ok = false;
    if (m.currentGameState == GAME_OVER && m.gameOverMessage.empty()) ok = false;
    if (!ok) ++s.violations;
}

struct CountEv : IGameEvents { int fouls = 0; void PlaySound(GameSound s) override { if (s == GameSound::Foul) ++fouls; } };

static DemoStats DemoGames(GameType gt, AIDifficulty diff, int games, unsigned seed, int maxFrames) {
    DemoStats s;
    for (int gi = 0; gi < games; ++gi) {
        GameController g; AIPlayer ai(g.model, g.rules); CountEv ev;
        g.SetEvents(&ev); g.SetAI(&ai);
        g.model.currentGameType = gt; g.model.g_isDemoMode = true; g.model.gameMode = HUMAN_VS_AI; g.model.isPlayer2AI = true;
        g.model.aiDifficulty = diff; g.model.targetScoreStraightPool = 10;
        g.rules.SeedRng(seed + gi); std::srand(seed + gi); g.rules.InitGame(false);
        g.model.g_isDemoMode = true; g.model.aiTurnPending = true;
        ++s.games;
        int frames = 0; GameState prev = g.model.currentGameState; int stuck = 0;
        while (frames < maxFrames && g.model.currentGameState != GAME_OVER) {
            g.Update(); ++frames;
            if (prev != SHOT_IN_PROGRESS && g.model.currentGameState == SHOT_IN_PROGRESS) ++s.shots;
            if (g.model.currentGameState == SHOT_IN_PROGRESS && prev == SHOT_IN_PROGRESS) stuck = 0;
            prev = g.model.currentGameState;
            if (frames % 30 == 0) Invariants(g.model, s);
        }
        for (auto& b : g.model.balls) if (b.id != 0 && b.isPocketed) ++s.pocketed;
        s.frames += frames; s.fouls += ev.fouls;
        if (g.model.currentGameState == GAME_OVER) ++s.finished;
        Invariants(g.model, s);
    }
    return s;
}

static void DemoTests() {
    struct C { const char* name; GameType gt; };
    const C cs[] = { { "8-ball      ", EIGHT_BALL_MODE }, { "9-ball      ", NINE_BALL }, { "straight pool", STRAIGHT_POOL } };
    const char* dn[] = { "EASY  ", "MEDIUM", "HARD  " };
    int totalViol = 0, totalFinished = 0, totalGames = 0;
    for (const C& c : cs)
        for (int d = 0; d < 3; ++d) {
            auto t0 = std::chrono::steady_clock::now();
            DemoStats s = DemoGames(c.gt, AIDifficulty(d), 8, 700u + d * 31, 120000);
            double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            printf("CPU vs CPU %s %s: %d games, %d finished, %5d shots, %4d balls sunk, %3d fouls, %d invariant violations (%.1fs)\n",
                   c.name, dn[d], s.games, s.finished, s.shots, s.pocketed, s.fouls, s.violations, sec);
            totalViol += s.violations; totalFinished += s.finished; totalGames += s.games;
            CHECK(s.shots > 0, "demo: the CPU actually takes shots");
        }
    CHECK(totalViol == 0, "demo games: no invariant violation (finite positions on the table, one cue ball, valid state)");
    CHECK(totalFinished >= totalGames * 3 / 4, "demo games: at least 75% of CPU-vs-CPU games reach a legal ending");
    printf("CPU vs CPU: %d of %d games finished\n", totalFinished, totalGames);
}

int main() {
    printf("== Stage 3b AI tests ==\n");
    DifferentialTests();
    DemoTests();
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
