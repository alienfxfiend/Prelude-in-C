// =============================================================================
//  PhysicsTests.cpp - platform independent tests for the Stage 2 Core library
//    g++ -std=c++20 -I. Tests/PhysicsTests.cpp Core/*.cpp -o physics_tests && ./physics_tests
//  1) Differential test: your ORIGINAL physics code (verbatim) vs pool::Physics on thousands of
//     random frames - every ball field must match exactly.
//  2) Behaviour tests: pockets, rails, containment, first-hit tracking, ApplyShot, undo, events.
// =============================================================================
#include "Core/Physics.h"
#include "Core/Geometry2D.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>

static int g_fail = 0, g_pass = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); ++g_fail; } else { ++g_pass; } } while (0)

// =============================================================================
//  The original code, in a namespace with the globals it expects
// =============================================================================
namespace orig {
using pool::BallType; using pool::GameState; using pool::SHOT_IN_PROGRESS; using pool::PocketEvent;
using pool::BALL_RADIUS; using pool::TABLE_LEFT; using pool::TABLE_RIGHT; using pool::TABLE_TOP; using pool::TABLE_BOTTOM;
using pool::TABLE_WIDTH; using pool::TABLE_HEIGHT; using pool::INNER_RIM_THICKNESS; using pool::CHAMFER_SIZE;
using pool::FRICTION; using pool::MIN_VELOCITY_SQ; using pool::PI;
using pool::MIDDLE_HOLE_VISUAL_RADIUS; using pool::CORNER_HOLE_VISUAL_RADIUS; using pool::pocketPositions;
namespace D2D1 { inline gfx::Vec2 Point2F(float x, float y) { return gfx::Vec2(x, y); } }
using D2D1_POINT_2F = gfx::Vec2;

struct Ball { int id; BallType type; float x, y, vx, vy; gfx::Color color; bool isPocketed; float rotationAngle, rotationAxis; };
std::vector<Ball> balls;
GameState currentGameState = pool::SHOWING_DIALOG;
int currentPlayer = 1;
pool::PlayerInfo player1Info{ pool::NONE, 0, L"" }, player2Info{ pool::NONE, 0, L"" };
int firstHitBallIdThisShot = -1; float firstHitTimeThisShot = -1.0f;
bool cueHitObjectBallThisShot = false, railHitAfterContact = false;
float cueSpinX = 0, cueSpinY = 0;
bool g_soundEffectsMuted = false;
enum { IDR_WAV_WALL = 1, IDR_WAV_HIT = 2, IDR_WAV_POCKET = 3 };
int soundCount[4] = {};
void PlayGameSound(int id) { soundCount[id]++; }
using TCHAR = wchar_t;
#define TEXT(x) L##x
constexpr int SND_FILENAME = 1, SND_NODEFAULT = 2;
int wallFileSounds = 0;                                   // original plays "wall.wav" from disk via PlaySound in the cushion code
inline void PlaySound(const wchar_t* name, void*, int) { if (name && name[0] == L'w') ++wallFileSounds; }
struct FakeThread { template <class F, class A> FakeThread(F f, A a) { f(a); } void detach() {} };
std::map<int, std::vector<D2D1_POINT_2F>> g_tempShotTrails;
std::vector<PocketEvent> g_pocketHistory;
std::vector<int> pocketedThisTurn;
int lastEightBallPocketIndex = -1;
const pool::Table* g_table = nullptr;
inline float GetDistanceSq(float x1, float y1, float x2, float y2) { float dx = x2 - x1, dy = y2 - y1; return dx * dx + dy * dy; }
Ball* GetBallById(int id) { for (auto& b : balls) if (b.id == id) return &b; return nullptr; }
bool IsPlayerOnEightBall(int player) {
    pool::PlayerInfo& pi = (player == 1) ? player1Info : player2Info;
    if (pi.assignedType != pool::NONE && pi.assignedType != pool::EIGHT_BALL && pi.ballsPocketedCount >= 7) {
        Ball* e = GetBallById(8); return e && !e->isPocketed; }
    return false;
}
// the original mask test, backed by the new CPU-rasterised masks (the mask itself is tested separately)
bool IsBallTouchingPocketMask_D2D(const Ball& b, int p) {
    pool::Ball pb{ b.id, b.type, b.x, b.y, b.vx, b.vy, b.color, b.isPocketed, b.rotationAngle, b.rotationAxis };
    return g_table->IsBallTouchingPocketMask(pb, p);
}
#include "Tests/OriginalPhysicsReference.inc"
} // namespace orig

// =============================================================================
//  helpers
// =============================================================================
using namespace pool;

struct CountingEvents : IPhysicsEvents {
    int wall = 0, hit = 0, pocket = 0, cue = 0, before = 0, hints = 0;
    float lastAngle = 0, lastPower = 0;
    void OnWallHit() override { ++wall; }
    void OnBallHit() override { ++hit; }
    void OnPocketed() override { ++pocket; }
    void OnCueStrike() override { ++cue; }
    void OnBeforeShot(float a, float p, float, float) override { ++before; lastAngle = a; lastPower = p; }
    void OnHintsInvalidated() override { ++hints; }
};

static Ball MakeBall(int id, float x, float y) {
    BallType t = id == 0 ? CUE_BALL : id == 8 ? EIGHT_BALL : id < 8 ? SOLID : STRIPE;
    return Ball{ id, t, x, y, 0.f, 0.f, GetBallColor(id), false, 0.f, 0.f };
}
static void Rack(GameModel& m, bool withCue = true) {
    m.balls.clear();
    if (withCue) m.balls.push_back(MakeBall(0, TABLE_LEFT + TABLE_WIDTH * 0.25f, TABLE_TOP + TABLE_HEIGHT / 2));
    int id = 1;
    const float d = BALL_RADIUS * 2.0f + 0.2f;
    for (int col = 0; col < 5; ++col)
        for (int row = 0; row <= col; ++row) {
            if (id > 15) break;
            m.balls.push_back(MakeBall(id++, RACK_POS_X + col * d * 0.866f, RACK_POS_Y + (row - col / 2.0f) * d));
        }
}
static pool::Ball ToPool(const orig::Ball& b) { return pool::Ball{ b.id, b.type, b.x, b.y, b.vx, b.vy, b.color, b.isPocketed, b.rotationAngle, b.rotationAxis }; }

static bool SameBall(const pool::Ball& a, const orig::Ball& b) {
    return a.id == b.id && a.x == b.x && a.y == b.y && a.vx == b.vx && a.vy == b.vy && a.isPocketed == b.isPocketed &&
           a.rotationAngle == b.rotationAngle && a.rotationAxis == b.rotationAxis;
}

// =============================================================================
//  1) differential test
// =============================================================================
static void DifferentialTest() {
    Table table;
    orig::g_table = &table;
    std::mt19937 rng(12345);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };

    long framesCompared = 0, mismatches = 0, trialsWithPockets = 0, trialsWithCueHits = 0;
    int firstMismatchTrial = -1, firstMismatchFrame = -1;
    const int TRIALS = 400, MAXFRAMES = 700;

    for (int trial = 0; trial < TRIALS && mismatches == 0; ++trial) {
        GameModel m; CountingEvents ev; Physics ph(m, table); ph.SetEvents(&ev);

        // random layout: 16 balls, random positions (some close to rails/pockets), random velocities on ALL balls
        m.balls.clear();
        for (int id = 0; id < 16; ++id) {
            for (int attempt = 0; attempt < 200; ++attempt) {
                float x = rnd(TABLE_LEFT + 5, TABLE_RIGHT - 5), y = rnd(TABLE_TOP + 5, TABLE_BOTTOM - 5);
                bool ok = true;
                for (auto& o : m.balls) if (GetDistanceSq(x, y, o.x, o.y) < 4 * BALL_RADIUS * BALL_RADIUS) ok = false;
                if (!ok) continue;
                Ball b = MakeBall(id, x, y);
                float sp = rnd(0.f, 14.f), an = rnd(0.f, 2 * PI);
                if ((trial % 3) != 0 || id == 0) { b.vx = std::cos(an) * sp; b.vy = std::sin(an) * sp; }
                m.balls.push_back(b); break;
            }
        }
        m.cueSpinX = rnd(-1, 1); m.cueSpinY = rnd(-1, 1);
        m.currentPlayer = 1 + (trial & 1);
        m.player1Info = { SOLID, 7, L"" }; m.player2Info = { STRIPE, trial % 8, L"" };
        m.currentGameState = SHOT_IN_PROGRESS;

        orig::balls.clear();
        for (auto& b : m.balls) orig::balls.push_back({ b.id, b.type, b.x, b.y, b.vx, b.vy, b.color, b.isPocketed, b.rotationAngle, b.rotationAxis });
        orig::currentGameState = SHOT_IN_PROGRESS; orig::currentPlayer = m.currentPlayer;
        orig::player1Info = m.player1Info; orig::player2Info = m.player2Info;
        orig::cueSpinX = m.cueSpinX; orig::cueSpinY = m.cueSpinY;
        orig::firstHitBallIdThisShot = -1; orig::firstHitTimeThisShot = -1; orig::cueHitObjectBallThisShot = false; orig::railHitAfterContact = false;
        orig::g_tempShotTrails.clear(); orig::g_pocketHistory.clear(); orig::pocketedThisTurn.clear(); orig::lastEightBallPocketIndex = -1;
        orig::soundCount[1] = orig::soundCount[2] = orig::soundCount[3] = 0; orig::wallFileSounds = 0;

        for (int f = 0; f < MAXFRAMES; ++f) {
            ph.UpdatePhysics();   orig::UpdatePhysics();
            ph.CheckCollisions(); orig::CheckCollisions();
            bool a = ph.CheckPockets(), b = orig::CheckPockets();
            ++framesCompared;
            bool same = (a == b) && m.balls.size() == orig::balls.size();
            for (size_t i = 0; same && i < m.balls.size(); ++i) same = SameBall(m.balls[i], orig::balls[i]);
            same = same && m.cueSpinX == orig::cueSpinX && m.cueSpinY == orig::cueSpinY &&
                   m.firstHitBallIdThisShot == orig::firstHitBallIdThisShot && m.firstHitTimeThisShot == orig::firstHitTimeThisShot &&
                   m.cueHitObjectBallThisShot == orig::cueHitObjectBallThisShot && m.railHitAfterContact == orig::railHitAfterContact &&
                   m.pocketedThisTurn == orig::pocketedThisTurn && m.lastEightBallPocketIndex == orig::lastEightBallPocketIndex &&
                   m.g_pocketHistory.size() == orig::g_pocketHistory.size();
            for (size_t i = 0; same && i < m.g_pocketHistory.size(); ++i)
                same = m.g_pocketHistory[i].ballId == orig::g_pocketHistory[i].ballId &&
                       m.g_pocketHistory[i].playerId == orig::g_pocketHistory[i].playerId &&
                       m.g_pocketHistory[i].wasOn8Ball == orig::g_pocketHistory[i].wasOn8Ball;
            if (!same) { ++mismatches; firstMismatchTrial = trial; firstMismatchFrame = f; break; }
        }
        // trails and event counts
        bool trailsSame = m.g_tempShotTrails.size() == orig::g_tempShotTrails.size();
        for (auto& kv : orig::g_tempShotTrails) {
            auto it = m.g_tempShotTrails.find(kv.first);
            if (it == m.g_tempShotTrails.end() || it->second.size() != kv.second.size()) { trailsSame = false; break; }
            for (size_t i = 0; i < kv.second.size(); ++i)
                if (it->second[i].x != kv.second[i].x || it->second[i].y != kv.second[i].y) trailsSame = false;
        }
        CHECK(trailsSame, "differential: recorded shot trails identical");
        if (mismatches == 0) {
            CHECK(ev.wall == orig::soundCount[orig::IDR_WAV_WALL] + orig::wallFileSounds, "differential: wall-hit event count == original wall sounds (rim resource + cushion file)");
            CHECK(ev.hit == orig::soundCount[orig::IDR_WAV_HIT], "differential: ball-hit event count == original sound calls");
            CHECK(ev.pocket == orig::soundCount[orig::IDR_WAV_POCKET], "differential: pocket event count == original sound calls");
        }
        if (!m.pocketedThisTurn.empty()) ++trialsWithPockets;
        if (m.cueHitObjectBallThisShot) ++trialsWithCueHits;
    }
    printf("differential: %ld frames x 16 balls compared, %ld mismatches (%d trials had pockets, %d had cue-ball contact)\n",
           framesCompared, mismatches, int(trialsWithPockets), int(trialsWithCueHits));
    if (mismatches) printf("  first mismatch: trial %d frame %d\n", firstMismatchTrial, firstMismatchFrame);
    CHECK(mismatches == 0, "differential: new Physics is bit-identical to the original code");
    CHECK(trialsWithPockets > TRIALS / 4, "differential: scenarios exercised pocketing");
}

// =============================================================================
//  2) behaviour tests
// =============================================================================
static void Step(Physics& ph) { ph.UpdatePhysics(); ph.CheckCollisions(); ph.CheckPockets(); }

static void TableTests() {
    Table t;
    CHECK(t.MaskSize() == 90, "mask canvas = (26+10)*2.5 = 90 px (same as original)");
    for (int p = 0; p < 6; ++p) {
        int count = 0; for (uint8_t v : t.Mask(p)) count += v;
        float expectMin = PI * GetPocketVisualRadius(p) * GetPocketVisualRadius(p) * 0.97f;
        CHECK(float(count) >= expectMin, "pocket mask covers at least the pocket circle");
        Ball b = MakeBall(3, pocketPositions[p].x, pocketPositions[p].y);
        CHECK(t.IsBallTouchingPocketMask(b, p), "ball centred on pocket touches its mask");
        Ball far = MakeBall(4, TABLE_LEFT + TABLE_WIDTH / 2, TABLE_TOP + TABLE_HEIGHT / 2 + 10);
        CHECK(!t.IsBallTouchingPocketMask(far, p), "ball at table centre does not touch any pocket");
    }
    // the V-cut should extend the opening towards the table for each pocket
    Ball a = MakeBall(1, pocketPositions[0].x + 22, pocketPositions[0].y + 22);   // diagonal inside the TL cut
    CHECK(t.IsBallTouchingPocketMask(a, 0), "corner pocket V-cut extends along the diagonal");
    Ball inCushion = MakeBall(1, TABLE_LEFT + TABLE_WIDTH * 0.25f, TABLE_TOP + 12);
    bool any = false; for (int p = 0; p < 6; ++p) any |= t.IsBallTouchingPocketMask(inCushion, p);
    CHECK(!any, "ball on the middle of a rail is not in any pocket");
    CHECK(Table::DistanceToNearestRail(TABLE_LEFT + TABLE_WIDTH / 2, TABLE_TOP + TABLE_HEIGHT / 2) == TABLE_HEIGHT / 2 - INNER_RIM_THICKNESS,
          "DistanceToNearestRail at table centre");
    CHECK(Table::DistanceToNearestRail(0, 0) == 0.0f, "DistanceToNearestRail clamps at 0 outside the table");
}

static void PocketingTests() {
    Table t;
    // Roll the cue ball into every pocket: corners along the 45-degree diagonal into the V-cut,
    // middle pockets straight down the centre line.
    struct Shot { float sx, sy, dx, dy; };
    const Shot shots[6] = {
        { 300, 345, -1, -1 }, { 500, 335, 0, -1 }, { 700, 345, 1, -1 },
        { 300, 325, -1,  1 }, { 500, 335, 0,  1 }, { 700, 325, 1,  1 } };
    for (int p = 0; p < 6; ++p) {
        GameModel m; Physics ph(m, t); CountingEvents ev; ph.SetEvents(&ev);
        m.balls.push_back(MakeBall(0, shots[p].sx, shots[p].sy));
        float len = std::sqrt(shots[p].dx * shots[p].dx + shots[p].dy * shots[p].dy);
        m.balls[0].vx = shots[p].dx / len * 10.f; m.balls[0].vy = shots[p].dy / len * 10.f;
        m.currentGameState = SHOT_IN_PROGRESS;
        for (int f = 0; f < 600 && !m.balls[0].isPocketed; ++f) Step(ph);
        CHECK(m.balls[0].isPocketed, "ball rolled at a pocket opening gets pocketed");
        CHECK(ev.pocket == 1, "exactly one pocket event");
        CHECK(m.pocketedThisTurn.size() == 1 && m.pocketedThisTurn[0] == 0, "pocketedThisTurn records the ball");
        CHECK(m.g_pocketHistory.size() == 1 && m.g_pocketHistory[0].ballId == 0, "pocket history recorded");
    }
    // a ball that hits the straight rail beside a corner (not the opening) bounces instead of dropping
    {
        GameModel m; Physics ph(m, t);
        m.balls.push_back(MakeBall(0, 300, 330));
        m.balls[0].vx = -8.f; m.balls[0].vy = -4.f;          // shallow line into the top rail near the corner
        m.currentGameState = SHOT_IN_PROGRESS;
        for (int f = 0; f < 120; ++f) Step(ph);
        CHECK(!m.balls[0].isPocketed, "shallow shot into the rail beside a corner pocket does not drop (same as original)");
    }
    // 8-ball records which pocket
    GameModel m; Physics ph(m, t);
    m.balls.push_back(MakeBall(8, TABLE_LEFT + 40, TABLE_TOP + 40));
    m.balls[0].vx = -3.f; m.balls[0].vy = -3.f;
    for (int f = 0; f < 200 && !m.balls[0].isPocketed; ++f) Step(ph);
    CHECK(m.balls[0].isPocketed && m.lastEightBallPocketIndex == 0, "8-ball pocketed in the top-left records pocket index 0");
}

static void ContainmentTests() {
    Table t;
    std::mt19937 rng(777);
    int stuck = 0, escaped = 0, nonfinite = 0;
    for (int shot = 0; shot < 150; ++shot) {
        GameModel m; Physics ph(m, t);
        Rack(m);
        m.currentGameState = SHOT_IN_PROGRESS;
        float a = std::uniform_real_distribution<float>(-0.4f, 0.4f)(rng);
        m.balls[0].vx = std::cos(a) * MAX_SHOT_POWER; m.balls[0].vy = std::sin(a) * MAX_SHOT_POWER;
        m.cueSpinX = std::uniform_real_distribution<float>(-1, 1)(rng); m.cueSpinY = std::uniform_real_distribution<float>(-1, 1)(rng);
        int f = 0;
        for (; f < 4000; ++f) {
            Step(ph);
            for (auto& b : m.balls) {
                if (b.isPocketed) continue;
                if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.vx) || !std::isfinite(b.vy)) ++nonfinite;
                if (b.x < TABLE_LEFT - 1 || b.x > TABLE_RIGHT + 1 || b.y < TABLE_TOP - 1 || b.y > TABLE_BOTTOM + 1) ++escaped;
            }
            if (!m.AreBallsMoving()) break;
        }
        if (f >= 4000) ++stuck;
    }
    CHECK(nonfinite == 0, "150 break shots: no NaN/inf values");
    CHECK(escaped == 0, "150 break shots: no ball ever leaves the table");
    CHECK(stuck == 0, "150 break shots: every shot comes to rest");
}

static void FirstHitTests() {
    Table t;
    GameModel m; Physics ph(m, t); CountingEvents ev; ph.SetEvents(&ev);
    m.balls.push_back(MakeBall(0, 300, 330));
    m.balls.push_back(MakeBall(5, 500, 330));
    m.balls.push_back(MakeBall(9, 700, 330));
    m.currentGameState = SHOT_IN_PROGRESS;
    m.balls[0].vx = 8.f;
    for (int f = 0; f < 300; ++f) Step(ph);
    CHECK(m.cueHitObjectBallThisShot, "cue ball contact recorded");
    CHECK(m.firstHitBallIdThisShot == 5, "first ball hit is the nearer ball (5), not the farther one");
    CHECK(ev.hit >= 1, "ball-hit event fired");
    // head-on equal-mass collision hands the velocity over
    GameModel m2; Physics p2(m2, t);
    m2.balls.push_back(MakeBall(0, 300, 330)); m2.balls.push_back(MakeBall(1, 322, 330));
    m2.balls[0].vx = 6.f;
    p2.UpdatePhysics(); p2.CheckCollisions();
    CHECK(std::fabs(m2.balls[0].vx) < 0.5f && m2.balls[1].vx > 4.5f, "head-on collision transfers momentum to the object ball");
}

static void WallTests() {
    Table t;
    GameModel m; Physics ph(m, t); CountingEvents ev; ph.SetEvents(&ev);
    m.balls.push_back(MakeBall(0, TABLE_LEFT + TABLE_WIDTH * 0.25f, TABLE_TOP + 100));
    m.balls[0].vy = -6.f;                                   // straight at the top rail, away from pockets
    m.currentGameState = SHOT_IN_PROGRESS;
    for (int f = 0; f < 60; ++f) Step(ph);
    CHECK(ev.wall >= 1, "wall-hit event fired on cushion contact");
    CHECK(m.balls[0].vy > 0.f, "ball bounces back from the top rail");
    CHECK(m.balls[0].y >= TABLE_TOP + BALL_RADIUS - 0.01f, "ball stays inside the cushion");
}

static void ApplyShotTests() {
    Table t;
    GameModel m; Physics ph(m, t); CountingEvents ev; ph.SetEvents(&ev);
    Rack(m);
    m.isOpeningBreakShot = true; m.g_hintActive = true; m.firstHitBallIdThisShot = 4; m.cueHitObjectBallThisShot = true;
    float cx = m.balls[0].x, cy = m.balls[0].y;
    ph.ApplyShot(10.0f, 0.0f, 0.0f, 0.0f);
    CHECK(ev.before == 1 && ev.lastPower == 10.0f, "OnBeforeShot fired first with the shot parameters");
    CHECK(ev.cue == 1, "cue-strike event fired for an audible shot");
    CHECK(std::fabs(m.balls[0].vx - 10.f) < 1e-5f && std::fabs(m.balls[0].vy) < 1e-5f, "angle 0, power 10 -> vx=10, vy=0");
    CHECK(!m.isOpeningBreakShot && !m.g_hintActive && ev.hints == 1, "break flag cleared, hints invalidated");
    CHECK(m.firstHitBallIdThisShot == -1 && !m.cueHitObjectBallThisShot, "foul tracking reset");
    CHECK(m.g_hasUndo && m.g_undoBackup.balls[0].x == cx && m.g_undoBackup.balls[0].y == cy, "undo state saved before the shot");
    CHECK(m.g_tempShotTrails.size() == 16 && m.g_tempShotTrails[0].size() == 1, "trail recording started for all 16 balls");
    ph.ApplyShot(0.05f, 0.0f, 0.0f, 0.0f);
    CHECK(ev.cue == 1, "a barely-touched cue ball makes no cue-strike sound");
    // spin: draw/follow and squirt
    GameModel m2; Physics p2(m2, t); Rack(m2);
    p2.ApplyShot(10.0f, 0.0f, 0.5f, 0.4f);
    CHECK(std::fabs(m2.balls[0].vx - (10.f + 0.4f * 0.5f)) < 1e-5f && std::fabs(m2.balls[0].vy - (-0.5f * 0.5f)) < 1e-5f, "english adds follow + squirt exactly as the original");
    // CPU shot invalidates undo
    GameModel m3; Physics p3(m3, t); Rack(m3); m3.isPlayer2AI = true; m3.currentPlayer = 2; m3.g_hasUndo = true;
    p3.ApplyShot(5, 0, 0, 0);
    CHECK(!m3.g_hasUndo, "a CPU shot invalidates undo");
}

static void ModelTests() {
    GameModel m; Rack(m);
    CHECK(m.GetCueBall() && m.GetBallById(8) && !m.GetBallById(99), "GetBallById / GetCueBall");
    CHECK(!m.AreBallsMoving(), "rack at rest");
    m.balls[3].vx = 1; CHECK(m.AreBallsMoving(), "AreBallsMoving detects movement");
    m.balls[3].vx = 0; m.balls[3].isPocketed = true; m.balls[3].vx = 5; CHECK(!m.AreBallsMoving(), "pocketed balls are ignored");
    m.balls[3].isPocketed = false; m.balls[3].vx = 0;
    // 8-ball state
    m.player1Info = { SOLID, 7, L"" };
    CHECK(m.IsPlayerOnEightBall(1) && !m.IsPlayerOnEightBall(2), "IsPlayerOnEightBall");
    m.GetBallById(8)->isPocketed = true; CHECK(!m.IsPlayerOnEightBall(1), "not on the 8 once it is pocketed");
    // 9-ball lowest
    m.GetBallById(1)->isPocketed = true; m.GetBallById(2)->isPocketed = true; m.UpdateLowestBall();
    CHECK(m.lowestBallOnTable == 3, "UpdateLowestBall");
    // valid cue positions
    GameModel v; Rack(v);
    CHECK(v.IsValidCueBallPosition(TABLE_LEFT + 150, TABLE_TOP + 200, true), "valid spot behind the headstring");
    CHECK(!v.IsValidCueBallPosition(HEADSTRING_X + 5, TABLE_TOP + 200, true), "invalid beyond the headstring when required");
    CHECK(!v.IsValidCueBallPosition(TABLE_LEFT + 5, TABLE_TOP + 200, false), "invalid inside the rail");
    CHECK(!v.IsValidCueBallPosition(RACK_POS_X, RACK_POS_Y, false), "invalid on top of another ball");
    // respawn + state
    srand(1); v.currentPlayer = 2; v.isPlayer2AI = true; v.balls[0].isPocketed = true;
    v.RespawnCueBall(true);
    CHECK(!v.balls[0].isPocketed && v.IsValidCueBallPosition(v.balls[0].x, v.balls[0].y, true), "respawned cue ball is on a valid spot");
    CHECK(v.currentGameState == BALL_IN_HAND_P2 && v.aiTurnPending, "respawn sets ball-in-hand for P2 and queues the AI");
    // undo roundtrip
    GameModel u; Rack(u); u.currentPlayer = 2; u.calledPocketP1 = 3; u.pocketCallMessage = L"hello";
    const float savedX = u.balls[1].x;
    u.SaveStateForUndo();
    u.balls[1].x += 50; u.currentPlayer = 1; u.calledPocketP1 = -1; u.pocketCallMessage = L""; u.shotPower = 9; u.pocketedThisTurn.push_back(1);
    u.RestoreStateFromUndo();
    CHECK(u.currentPlayer == 2 && u.calledPocketP1 == 3 && u.pocketCallMessage == L"hello" && u.shotPower == 0 && u.pocketedThisTurn.empty(), "undo restores state and resets transient shot vars");
    CHECK(u.balls[1].x == savedX, "undo restores ball positions");
}

static void GeometryTests2() {
    CHECK(GetDistance(0, 0, 3, 4) == 5.f, "GetDistance");
    CHECK(PointToLineSegmentDistanceSq({ 5, 5 }, { 0, 0 }, { 10, 0 }) == 25.f, "point-segment distance (projection inside)");
    CHECK(PointToLineSegmentDistanceSq({ 13, 4 }, { 0, 0 }, { 10, 0 }) == 25.f, "point-segment distance (clamped to end)");
    gfx::Vec2 hit;
    CHECK(LineSegmentIntersection({ 0, 0 }, { 10, 10 }, { 0, 10 }, { 10, 0 }, hit) && std::fabs(hit.x - 5) < 1e-5f, "segment intersection");
    CHECK(!LineSegmentIntersection({ 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, hit), "parallel segments do not intersect");
    CHECK(PointInTriangle({ 1, 1 }, { 0, 0 }, { 4, 0 }, { 0, 4 }) && !PointInTriangle({ 3, 3 }, { 0, 0 }, { 4, 0 }, { 0, 4 }), "PointInTriangle");
}

int main() {
    printf("== Stage 2 Core tests ==\n");
    DifferentialTest();
    TableTests(); PocketingTests(); ContainmentTests(); FirstHitTests(); WallTests(); ApplyShotTests(); ModelTests(); GeometryTests2();
    printf("%d checks passed, %d failed\n%s\n", g_pass, g_fail, g_fail ? "FAILED" : "ALL PASSED");
    return g_fail;
}
